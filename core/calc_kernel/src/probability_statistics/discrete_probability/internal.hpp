// Infinit Lab — discrete mathematics and probability solver plugin: declarations shared inside the discrete_prob_plugin domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "kernel/plugins.hpp"

#include "kernel/action_registry.hpp"
#include "infinit/discrete.hpp"
#include "infinit/probability.hpp"

#include "probability_statistics/discrete_probability/internal.hpp"
#include "kernel/plugin_util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace calc_kernel {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace discrete_prob_plugin_detail {

using detail::Ex;

using infinit::discrete::Congruence;

std::string trimCopy(const std::string& text);

std::vector<std::string> splitTopLevelBy(const std::string& text, char separator);

bool parseInt(const std::string& text, long long* out);

bool parseDecimalRational(const std::string& text, ode::Rational* out);

bool toSafeInt(long long v, int* out, int minValue = 0, int maxValue = 1000000);

bool parseRational(const std::string& text, ode::Rational* out);

std::string callBody(const std::string& expression);

std::vector<long long> parseIntList(const std::string& text);

std::vector<ode::Rational> parseRationalList(const std::string& text);

bool parseDouble(const std::string& text, double* out);

std::vector<double> parseDoubleList(const std::string& text);

std::string numberText(double value);

struct EdgeText {
    int from{0};
    int to{0};
    long long weight{1};
};

bool parseEdge(const std::string& text, EdgeText* edge);

bool parseEdgeList(const std::string& text, std::vector<EdgeText>* edges);

std::string rationalText(const ode::Rational& value);

std::string joinEdges(const std::vector<EdgeText>& edges);

SolveOutcome plainOutcome(const SolveRequest& req, const std::string& expr,
                          const std::string& latex);

SolveOutcome numericOutcome(const SolveRequest& req, const std::string& expr,
                           const std::string& latex);

std::unique_ptr<ISolverPlugin> makeDiscreteProbabilityPluginImpl();

} // namespace discrete_prob_plugin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
