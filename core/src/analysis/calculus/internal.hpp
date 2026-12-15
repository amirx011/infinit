// Infinit Lab — differentiation and exact integration: declarations shared inside the calculus domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "foundation/expression/expr.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/numeric/numeric.hpp"
#include <functional>
#include <set>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace calculus_detail {

bool linearIn(const Ex& e, const std::string& x, Ex& a, Ex& b);

Ex Integral(const Ex& f, const std::string& x);

Ex lnAbs(const Ex& u);

bool hasIntegral(const Ex& a);

Ex substituteExpr(const Ex& a, const Ex& target, const Ex& rep);

Ex rewriteQuotients(const Ex& a);

void collectSubCandidates(const Ex& a, const Ex& whole, std::vector<Ex>& out);

Ex replaceEvenPowers(const Ex& e, const std::string& x, const Ex& u);

Ex replacePowerMultiple(const Ex& e, const std::string& x, long long k,
                               const Ex& u);

} // namespace calculus_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
