// infinit — advanced symbolic ODE workbenches (Phase 4).
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "workbenches/topics.hpp"

namespace ode {

Result dOperatorTopic(const TopicRequest& req, bool en);
Result singularSolutionsTopic(const TopicRequest& req, bool en);
Result abelTopic(const TopicRequest& req, bool en);
Result lieSymmetryTopic(const TopicRequest& req, bool en);
Result picardLindelofTopic(const TopicRequest& req, bool en);

} // namespace ode
