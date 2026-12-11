// Infinit Lab — General Calculator proof tree.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <string>
#include <vector>

namespace calc_kernel {

struct StepRecord {
    std::string title;
    std::string latex;
    std::string note;
    std::string rule;
};

struct ProofTree {
    std::vector<StepRecord> steps;

    void add(std::string title, std::string latex, std::string rule = {},
             std::string note = {}) {
        steps.push_back(StepRecord{std::move(title), std::move(latex),
                                   std::move(note), std::move(rule)});
    }
    bool empty() const { return steps.empty(); }
    void clear() { steps.clear(); }
};

} // namespace calc_kernel
