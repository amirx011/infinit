// Infinit Lab — topic workbench.
//
// The curriculum pages (applications, numerical methods, transforms, systems
// and PDEs) share one request shape: a topic id plus named numeric and string
// parameters.  Keeping the dispatcher here means the JSON API stays a thin
// adapter and the Flutter side can use a single generic form.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "foundation/model/solver.hpp"

#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>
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
        if (it != strs.end() && !it->second.empty()) return it->second;
        // A client may send a numeric parameter such as p as a JSON number.
        // Serialise it so text readers (rational probabilities, formulas) do
        // not silently fall back to the topic default.
        auto numIt = nums.find(key);
        if (numIt != nums.end() && std::isfinite(numIt->second)) {
            std::ostringstream out;
            out << std::setprecision(15) << numIt->second;
            return out.str();
        }
        return fallback;
    }

    // List and matrix text keep an explicit empty string: an empty data column,
    // point list or matrix is invalid input, not a request for the topic's
    // default.  `text` above keeps the fallback for scalar selectors and
    // expressions, where a blank field means "use the default".
    std::string listText(const std::string& key, const std::string& fallback = "") const {
        auto it = strs.find(key);
        if (it != strs.end()) return it->second;
        auto numIt = nums.find(key);
        if (numIt != nums.end() && std::isfinite(numIt->second)) {
            std::ostringstream out;
            out << std::setprecision(15) << numIt->second;
            return out.str();
        }
        return fallback;
    }

    std::string matrixText(const std::string& key, const std::string& fallback) const {
        return listText(key, fallback);
    }
};

Result solveTopic(const TopicRequest& req);

// Free-form PDE input front-end.  Recognises textbook derivative notation and
// dispatches the supported constant-coefficient forms to the PDE workbenches.
Result solvePDE(const std::string& input, const std::string& lang = "en");

} // namespace ode
