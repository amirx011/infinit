// Infinit Lab — ODE classification and exact solvers
// SPDX-License-Identifier: Apache-2.0
#include "expr.hpp"
#include "poly.hpp"
#include "solver.hpp"
#include "numeric.hpp"
#include "special_functions.hpp"
#include "localize.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <complex>
#include <functional>
#include <numeric>
#include <set>
#include <utility>

namespace ode {

#include "ode/helpers.inc"
#include "ode/first_order.inc"
#include "ode/higher_order.inc"
#include "ode/variable_coefficients.inc"
#include "ode/api.inc"
#include "ode/properties.inc"
#include "ode/trajectories.inc"
} // namespace ode
