// Infinit Lab — topic workbench.
//
// The curriculum pages (applications, numerical methods, transforms, systems
// and PDEs) share one request shape: a topic id plus named numeric and string
// parameters.  Keeping the dispatcher here means the JSON API stays a thin
// adapter and the Flutter side can use a single generic form.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "solver.hpp"

#include <cmath>
#include <map>
#include <string>

namespace ode {

// Round a numeric parameter into [lo, hi].  Casting a double outside the int
// range is undefined behaviour and can wrap into a huge loop bound, so the
// range check happens in double arithmetic before the cast.
inline int clampedInt(double v, int lo, int hi) {
    if (!std::isfinite(v)) return lo;
    const double r = std::round(v);
    if (r <= static_cast<double>(lo)) return lo;
    if (r >= static_cast<double>(hi)) return hi;
    return static_cast<int>(r);
}

struct TopicRequest {
    std::string topic;
    std::map<std::string, double> nums;
    std::map<std::string, std::string> strs;
    std::string lang = "en";

    double number(const std::string& key, double fallback) const {
        auto it = nums.find(key);
        return it == nums.end() ? fallback : it->second;
    }
    std::string text(const std::string& key, const std::string& fallback = "") const {
        auto it = strs.find(key);
        return it == strs.end() ? fallback : it->second;
    }
};

Result solveTopic(const TopicRequest& req);

} // namespace ode
