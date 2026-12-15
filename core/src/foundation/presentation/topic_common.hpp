// Infinit Lab — shared response, formatting and numeric helpers for the topic
// workbenches.
//
// Every topic translation unit used to carry its own copy of these helpers,
// with slightly different zero-snapping thresholds (1e-10, 1e-12, 1e-13,
// 1e-14) that nobody could change safely.  The body lives here once; each unit
// still states its own threshold in a one-line wrapper, so the difference is
// visible where it matters instead of hidden in a copy.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"

#include <cmath>
#include <cstdio>
#include <string>

// pi as a double.  Exact identities keep the symbol "pi"; this value is only
// for numeric work (radian/degree conversion, scan grids).
inline constexpr double kPi = 3.14159265358979323846;

// Prints a double for a human: %g with trailing zeros trimmed, "nan"/"inf"
// spelled out, and magnitudes below zeroEpsilon shown as an honest zero
// (numerical integration leaves ~1e-16 noise on terms that are exactly zero).
// zeroEpsilon <= 0 disables the snapping, for quantities whose sign matters.
inline std::string formatNumber(double v, int digits, double zeroEpsilon) {
    if (std::isnan(v)) return "nan";
    if (!std::isfinite(v)) return v < 0 ? "-inf" : "inf";
    if (zeroEpsilon > 0.0 && std::fabs(v) < zeroEpsilon) return "0";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*g", digits, v);
    std::string s(buf);
    if (s.find('.') != std::string::npos && s.find('e') == std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    return s;
}

// A double as an exact constant.  Num(double) would silently truncate through
// the Num(long long) overload, so every real value travels through
// Rational::fromDouble; a non-finite value has no exact form and yields null.
inline ode::Ex numEx(double v) {
    if (!std::isfinite(v)) return nullptr;
    return ode::Num(ode::Rational::fromDouble(v));
}

inline void baseId(ode::Result& r, const std::string& typeId,
                   const std::string& variable = "") {
    r.ok = true;
    r.mode = "topic";
    r.typeId = typeId;
    r.variable = variable;
    r.engine = "native";
    r.closedForm = true;
    r.verified = true;
}

inline void failCode(ode::Result& r, const std::string& code) {
    r.ok = false;
    r.errorCode = code;
    r.verified = false;
    r.error.clear();
}

inline void addStep(ode::Result& r, const std::string& titleKey,
                    const ode::Ex& math = nullptr, const std::string& noteKey = "",
                    const std::string& params = "", const std::string& noteMath = "") {
    ode::Step s;
    s.titleKey = titleKey;
    s.math = math;
    s.noteKey = noteKey;
    s.params = params;
    s.noteMath = noteMath;
    r.steps.push_back(std::move(s));
}

// A step whose explanation is already localised text rather than an i18n key.
inline void addStepRaw(ode::Result& r, const std::string& titleKey, const ode::Ex& math,
                       const std::string& rawNote) {
    ode::Step s;
    s.titleKey = titleKey;
    s.math = math;
    s.note = rawNote;
    r.steps.push_back(std::move(s));
}
