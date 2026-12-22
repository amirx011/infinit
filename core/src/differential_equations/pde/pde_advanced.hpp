// infinit — advanced PDE workbenches: quasilinear characteristics and
// Burgers, curvilinear Laplace/heat/wave problems, Poisson/Helmholtz
// eigenfunction expansions and variable-coefficient classification.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "workbenches/topics.hpp"

namespace ode {

Result pdeHeatKernelTopic(const TopicRequest& req, bool en);
Result pdeBurgersTopic(const TopicRequest& req, bool en);
Result pdeQuasilinearTopic(const TopicRequest& req, bool en);
Result pdeDiskTopic(const TopicRequest& req, bool en);
Result pdeAnnulusTopic(const TopicRequest& req, bool en);
Result pdeMembraneTopic(const TopicRequest& req, bool en);
Result pdeSphereTopic(const TopicRequest& req, bool en);
Result pdePoissonTopic(const TopicRequest& req, bool en);
Result pdeHelmholtzTopic(const TopicRequest& req, bool en);
Result pdeClassifyVarTopic(const TopicRequest& req, bool en);

} // namespace ode
