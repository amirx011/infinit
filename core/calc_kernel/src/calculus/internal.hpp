// infinit — exact calculus solver plugin: declarations shared inside the calculus domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "kernel/plugins.hpp"

#include "calculus/gruntz.hpp"
#include "calculus/internal.hpp"
#include "kernel/plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "foundation/numeric/numeric.hpp"

#include "foundation/expression/poly.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace calc_kernel {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace calculus_detail {

using detail::Ex;

using detail::ExactLimit;

using ode::Rational;

double approx(const Ex& e);

double boundValue(const Ex& e);

Ex parsePoint(const std::string& text, const std::string& var, bool* ok);

Ex infinityPoint(int sign);

Ex differenceAt(const Ex& F, const std::string& var, const Ex& point);

SolveOutcome mapLimit(const SolveRequest& req, const Ex& f, const std::string& var,
                      const Ex& point, int dir);

bool linearArgument(const Ex& arg, const std::string& var, Ex* a, Ex* b);

std::vector<Ex> denominatorRoots(const Ex& f, const std::string& var,
                                 double lo, double hi, bool hasLoInf = false,
                                 bool hasHiInf = false, int maxPoles = 64);

bool poleDiverges(const Ex& f, const std::string& var, const Ex& point);

bool unboundedTrigPole(const Ex& f, const std::string& var, const Ex& bound);

std::vector<Ex> nonPolynomialDenominators(const Ex& f, const std::string& var);

bool divergesNear(const Ex& f, const std::string& var, double r, double scale);

bool sampledInteriorSingularity(const Ex& f, const std::string& var, double low,
                                double high);

SolveOutcome integrate(const SolveRequest& req, const Ex& f, const std::string& var,
                       bool definite, const Ex& lower, const Ex& upper);

Rational chooseRational(long long n, long long k);

std::vector<Rational> bernoulliNumbers(int upto);

Ex powerSumSymbolic(int degree, const Ex& nSym, const std::vector<Rational>& B);

Ex telescopingSum(const Ex& term, const std::string& index, const Ex& lower,
                  const Ex& upper);

Ex geometricSum(const Ex& core, const Ex& coeff, const std::string& index,
                const Rational& start, const Ex& upper, bool toInfinity);

Ex computeTaylor(const Ex& f, const std::string& var, const Ex& center, int order);

Ex evalNestedDiff(const Ex& e, const std::string& fallbackVar);

bool splitAlternatingSign(const Ex& term, const std::string& index, Ex* positive,
                          bool* hasAlternating, int* constantSign);

Ex alternatingHarmonicSum(const Ex& core, const Ex& coeff, const std::string& index,
                          const Rational& start);

bool classifySeries(const Ex& term, const std::string& index, const Rational& start,
                    bool* converges, std::string* rule);

std::unique_ptr<ISolverPlugin> makeCalculusPluginImpl();

} // namespace calculus_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
