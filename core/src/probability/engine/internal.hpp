// infinit — probability workbenches: declarations shared inside the probability domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "infinit/probability.hpp"

#include "infinit/discrete.hpp"
#include "analysis/special_functions/special_functions.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <utility>

namespace infinit {
namespace probability {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

Rational jointCell(const JointPmfTable& table, std::size_t i, std::size_t j);

bool jointGridSound(const JointPmfTable& table);

bool discreteLawSound(const std::vector<Rational>& values,
                      const std::vector<Rational>& probabilities);

double regularizedIncompleteGammaUpper(double a, double x);

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace probability
} // namespace infinit
