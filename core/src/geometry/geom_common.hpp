// infinit — shared boilerplate for the geometry workbenches.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "foundation/expression/expr.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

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

// A geometry field holds a numeric value.  A free symbol has no value in a
// request, and evalReal would silently read it as zero, which can turn an
// invalid input into a verified but wrong answer.  pi and e are constants.
inline void requireNumericEntry(const Ex& e, const std::string& key) {
    std::vector<std::string> symbols;
    collectSymbols(e, symbols);
    for (const std::string& symbol : symbols) {
        if (symbol != "pi" && symbol != "e")
            throw EngineError("geom_bad_data", "the entries must be numeric",
                              key);
    }
}

// Reads a coordinate from the string map, or from the numeric map when the
// client sent a plain number.  Exact text ("sqrt(2)", "pi/3") is preferred.
inline Ex parseCoord(const TopicRequest& req, const std::string& key,
                     const std::string& fallback) {
    const auto text = req.strs.find(key);
    std::string raw;
    if (text != req.strs.end()) {
        raw = text->second;
        const auto first = raw.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            raw.clear();
        } else {
            const auto last = raw.find_last_not_of(" \t\r\n");
            raw = raw.substr(first, last - first + 1);
        }
    }
    if (raw.empty()) {
        const auto number = req.nums.find(key);
        if (number != req.nums.end() && std::isfinite(number->second)) {
            return simplify(Num(Rational::fromDouble(number->second)));
        }
        raw = fallback;
    }
    Ex e = simplify(parseExpr(raw));
    if (!e) throw EngineError("bad_characters", "invalid coordinate", key);
    requireNumericEntry(e, key);
    return e;
}

// Splits a coordinate/matrix list into expression tokens.  Commas,
// semicolons, colons, brackets and whitespace separate tokens; parentheses
// stay inside a token so exact entries such as sqrt(2) survive.  Point
// notation like "(1, 2)" arrives as "(1" and "2)", so unmatched enclosing
// parentheses are trimmed from each token.  The parser has unary functions
// only, which is what makes a comma inside parentheses a list separator.
inline std::vector<std::string> listTokens(const std::string& raw) {
    auto countChar = [](const std::string& token, char wanted) {
        return static_cast<long>(std::count(token.begin(), token.end(), wanted));
    };
    auto trimSpace = [](std::string& s) {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            s.clear();
            return;
        }
        const auto last = s.find_last_not_of(" \t\r\n");
        s = s.substr(first, last - first + 1);
    };

    bool hasExplicitSeparator = false;
    for (char ch : raw) {
        if (ch == ',' || ch == ';' || ch == ':' || ch == '[' || ch == ']') {
            hasExplicitSeparator = true;
            break;
        }
    }

    // First split on explicit separators; internal whitespace is kept.
    std::vector<std::string> segments;
    std::string current;
    for (char ch : raw) {
        if (ch == ',' || ch == ';' || ch == ':' || ch == '[' || ch == ']') {
            if (!current.empty()) segments.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) segments.push_back(current);

    std::vector<std::string> out;
    auto pushToken = [&](std::string token) {
        trimSpace(token);
        while (!token.empty() && token.front() == '(' &&
               countChar(token, '(') > countChar(token, ')')) {
            token.erase(token.begin());
        }
        while (!token.empty() && token.back() == ')' &&
               countChar(token, ')') > countChar(token, '(')) {
            token.pop_back();
        }
        trimSpace(token);
        if (!token.empty()) out.push_back(token);
    };

    for (std::string segment : segments) {
        trimSpace(segment);
        if (segment.empty()) continue;
        std::istringstream in(segment);
        std::vector<std::string> pieces;
        std::string piece;
        while (in >> piece) pieces.push_back(piece);
        bool spacedOperator = false;
        for (const auto& p : pieces) {
            if (p == "+" || p == "-" || p == "*" || p == "/" || p == "^") {
                spacedOperator = true;
                break;
            }
        }
        if (!spacedOperator && (hasExplicitSeparator || pieces.size() > 1)) {
            for (const auto& p : pieces) pushToken(p);
        } else {
            pushToken(segment);
        }
    }
    return out;
}

inline double realValue(const Ex& e, bool* ok = nullptr) {
    bool local = false;
    const double value = evalReal(e, {}, ok == nullptr ? &local : ok);
    return value;
}

inline std::string decimalText(double value, int digits = 6) {
    if (!std::isfinite(value)) return "nan";
    std::ostringstream out;
    out << std::setprecision(digits) << value;
    return out.str();
}

inline std::string degreesText(double degrees, int digits = 4) {
    return decimalText(degrees, digits) + " deg";
}

inline std::string point2Text(const Ex& x, const Ex& y) {
    return "(" + toPlain(x) + ", " + toPlain(y) + ")";
}

inline std::string point3Text(const Ex& x, const Ex& y, const Ex& z) {
    return "(" + toPlain(x) + ", " + toPlain(y) + ", " + toPlain(z) + ")";
}

inline double acosDegrees(const Ex& cosine, bool* ok = nullptr) {
    bool local = false;
    bool* valid = ok == nullptr ? &local : ok;
    const double value = realValue(cosine, valid);
    if (!*valid || !std::isfinite(value)) return 0.0;
    const double clamped = std::max(-1.0, std::min(1.0, value));
    return std::acos(clamped) * 180.0 / 3.14159265358979323846;
}

inline double atan2Degrees(double y, double x) {
    return std::atan2(y, x) * 180.0 / 3.14159265358979323846;
}

// A line a x + b y + c = 0 with printable integer/rational coefficients.
inline std::string line2Text(const Ex& a, const Ex& b, const Ex& c) {
    return toPlain(a) + " x + " + toPlain(b) + " y + " + toPlain(c) + " = 0";
}

// Formats sum_i c_i body_i with an explicit sign and without a redundant
// coefficient of one.  An empty body is a constant term.  A symbolic
// coefficient keeps its parentheses so the sum stays unambiguous.
inline std::string sumTerms(
    const std::vector<std::pair<Ex, std::string>>& terms) {
    std::string out;
    for (const auto& term : terms) {
        const Ex& c = term.first;
        if (!c || c->isZero()) continue;
        bool negative = false;
        Ex magnitude = c;
        if (c->isNum() && c->num.n < 0) {
            negative = true;
            magnitude = Num(-c->num);
        }
        std::string piece;
        if (term.second.empty()) {
            piece = toPlain(magnitude);
        } else if (magnitude->isOne()) {
            piece = term.second;
        } else if (magnitude->isNum()) {
            piece = toPlain(magnitude) + " " + term.second;
        } else {
            piece = "(" + toPlain(magnitude) + ") " + term.second;
        }
        if (out.empty()) {
            out = negative ? "-" + piece : piece;
        } else {
            out += negative ? " - " + piece : " + " + piece;
        }
    }
    return out.empty() ? "0" : out;
}

constexpr double kPi = 3.14159265358979323846;

inline Ex sq(const Ex& e) { return Mul(e, e); }
inline Ex absEx(const Ex& e) { return Fn("abs", {e}); }

// Degrees to radians, kept symbolic so exact angles survive.
inline Ex radians(const Ex& degrees) {
    return Mul(degrees, Sym("pi"), Num(Rational(1, 180)));
}
inline Ex sinDeg(const Ex& degrees) { return Fn("sin", {radians(degrees)}); }
inline Ex cosDeg(const Ex& degrees) { return Fn("cos", {radians(degrees)}); }

inline double degreesValue(const Ex& degrees, bool* ok = nullptr) {
    return realValue(degrees, ok);
}

inline Ex degreesFromRadians(double radiansValue) {
    return Num(Rational::fromDouble(radiansValue * 180.0 / kPi));
}

inline Ex acosDegreesEx(const Ex& cosine) {
    bool ok = false;
    double value = realValue(cosine, &ok);
    if (!ok || !std::isfinite(value)) return Num(0);
    value = std::max(-1.0, std::min(1.0, value));
    return degreesFromRadians(std::acos(value));
}

inline Ex asinDegreesEx(const Ex& sine) {
    bool ok = false;
    double value = realValue(sine, &ok);
    if (!ok || !std::isfinite(value)) return Num(0);
    value = std::max(-1.0, std::min(1.0, value));
    return degreesFromRadians(std::asin(value));
}

inline bool nearZero(const Ex& e, double tol = 1e-9) {
    if (isZeroEx(e)) return true;
    bool ok = false;
    const double value = realValue(e, &ok);
    return ok && std::isfinite(value) && std::fabs(value) <= tol;
}

inline bool nearEqual(const Ex& a, const Ex& b, double tol = 1e-8) {
    bool oka = false;
    bool okb = false;
    const double va = realValue(a, &oka);
    const double vb = realValue(b, &okb);
    if (!oka || !okb || !std::isfinite(va) || !std::isfinite(vb)) return false;
    return std::fabs(va - vb) <=
           tol * std::max(1.0, std::max(std::fabs(va), std::fabs(vb)));
}

inline bool positive(const Ex& e) {
    bool ok = false;
    const double value = realValue(e, &ok);
    return ok && std::isfinite(value) && value > 0.0;
}

inline int integerValue(const Ex& e, bool* ok) {
    bool local = false;
    bool* valid = ok == nullptr ? &local : ok;
    const double value = realValue(e, valid);
    if (!*valid || !std::isfinite(value)) return 0;
    // llround and the cast to int are undefined outside their ranges.
    if (value < -2147483648.0 || value > 2147483647.0) {
        *valid = false;
        return 0;
    }
    const int n = static_cast<int>(std::llround(value));
    if (std::fabs(value - static_cast<double>(n)) > 1e-9) *valid = false;
    return n;
}

inline std::string vector3Text(const Ex& x, const Ex& y, const Ex& z) {
    return "(" + toPlain(x) + ", " + toPlain(y) + ", " + toPlain(z) + ")";
}

inline std::string plane3Text(const Ex& a, const Ex& b, const Ex& c,
                              const Ex& d) {
    return toPlain(a) + " x + " + toPlain(b) + " y + " + toPlain(c) +
           " z + " + toPlain(d) + " = 0";
}

// Exact 2D orientation helpers shared by the plane geometry and clipping
// workbenches.  `signOfEx` classifies an exact expression by its value; a
// rational coefficient keeps its sign even when the double value underflows.
inline int signOfEx(const Ex& e) {
    const Ex s = simplifyStrong(e);
    if (!s) return 0;
    if (s->isNum()) {
        return s->num.n > 0 ? 1 : (s->num.n < 0 ? -1 : 0);
    }
    if (isZeroEx(s)) return 0;
    bool ok = false;
    const double value = realValue(s, &ok);
    if (!ok || !std::isfinite(value)) return 0;
    return value > 0.0 ? 1 : -1;
}

inline Ex orient2dEx(const Vec2Ex& a, const Vec2Ex& b, const Vec2Ex& c) {
    return cross2(sub2(b, a), sub2(c, a));
}

inline bool onSegmentEx(const Vec2Ex& a, const Vec2Ex& b, const Vec2Ex& p) {
    if (signOfEx(orient2dEx(a, b, p)) != 0) return false;
    auto between = [](const Ex& value, const Ex& end1, const Ex& end2) {
        const int s1 = signOfEx(Add({value, Mul(Num(-1), end1)}));
        const int s2 = signOfEx(Add({value, Mul(Num(-1), end2)}));
        return (s1 >= 0 && s2 <= 0) || (s1 <= 0 && s2 >= 0);
    };
    return between(p.x, a.x, b.x) && between(p.y, a.y, b.y);
}

inline bool segmentsCrossEx(const Vec2Ex& a, const Vec2Ex& b,
                            const Vec2Ex& c, const Vec2Ex& d) {
    const int o1 = signOfEx(orient2dEx(a, b, c));
    const int o2 = signOfEx(orient2dEx(a, b, d));
    const int o3 = signOfEx(orient2dEx(c, d, a));
    const int o4 = signOfEx(orient2dEx(c, d, b));
    if (((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) &&
        ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0))) {
        return true;
    }
    if (o1 == 0 && onSegmentEx(a, b, c)) return true;
    if (o2 == 0 && onSegmentEx(a, b, d)) return true;
    if (o3 == 0 && onSegmentEx(c, d, a)) return true;
    if (o4 == 0 && onSegmentEx(c, d, b)) return true;
    return false;
}

}  // namespace ode::geom
