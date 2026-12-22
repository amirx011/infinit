// infinit — advanced transform workbenches (Phase 4).
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "workbenches/topics.hpp"

namespace ode {

Result laplaceSystemTopic(const TopicRequest& req, bool en);
Result laplaceIvpHigherTopic(const TopicRequest& req, bool en);
Result laplacePeriodicTopic(const TopicRequest& req, bool en);
Result volterraTopic(const TopicRequest& req, bool en);
Result fourierSymbolicTopic(const TopicRequest& req, bool en);

} // namespace ode
