// Infinit Lab — discrete mathematics, logic, graph and probability
// workbenches.
//
// Every topic here answers from the exact engines in infinit/discrete.hpp and
// infinit/probability.hpp.  Rational answers stay rational, and a closed form
// is only claimed when the engine returned one.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "workbenches/topics.hpp"

namespace ode {

// Handles the discrete/logic/graph catalogue (topic ids starting with
// `discrete_`, plus the graph and number-theory workbenches).
Result solveDiscreteTopic(const TopicRequest& req);

// Handles the probability/statistics catalogue.
Result solveProbabilityTopic(const TopicRequest& req);

bool isDiscreteTopic(const std::string& topic);
bool isProbabilityTopic(const std::string& topic);

} // namespace ode
