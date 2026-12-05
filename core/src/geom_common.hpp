// Infinit Lab — shared boilerplate for the geometry workbenches.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "expr.hpp"
#include "solver.hpp"
#include "topics.hpp"

#include <cmath>

namespace ode::geom {

inline void baseId(Result& r, const std::string& typeId,
                   const std::string& variable = "") {
    r.ok = true;
    r.mode = "topic";
    r.typeId = typeId;
    r.variable = variable;
    r.engine = "native";
    r.closedForm = true;
    r.verified = true;
}

inline void failCode(Result& r, const std::string& code,
                     const std::string& detail = "") {
    r.ok = false;
    r.verified = false;
    r.errorCode = code;
    r.errorDetail = detail;
    r.error.clear();
}

inline void addStep(Result& r, const std::string& titleKey,
                    const Ex& math = nullptr,
                    const std::string& noteKey = "",
                    const std::string& params = "",
                    const std::string& noteMath = "") {
    Step s;
    s.titleKey = titleKey;
    s.math = math;
    s.noteKey = noteKey;
    s.params = params;
    s.noteMath = noteMath;
    r.steps.push_back(std::move(s));
}

// Reads a coordinate from the string map, or from the numeric map when the
// client sent a plain number.  Exact text ("sqrt(2)", "pi/3") is preferred.
inline Ex parseCoord(const TopicRequest& req, const std::string& key,
                     const std::string& fallback) {
    const auto text = req.strs.find(key);
    if (text == req.strs.end()) {
        const auto number = req.nums.find(key);
        if (number != req.nums.end() && std::isfinite(number->second)) {
            return simplify(Num(Rational::fromDouble(number->second)));
        }
    }
    const std::string raw = text == req.strs.end() ? fallback : text->second;
    Ex e = simplify(parseExpr(raw));
    if (!e) throw EngineError("bad_characters", "invalid coordinate", key);
    return e;
}

}  // namespace ode::geom
