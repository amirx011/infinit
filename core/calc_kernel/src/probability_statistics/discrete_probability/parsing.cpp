// Infinit Lab — discrete mathematics and probability solver plugin: parsing implementation.
// SPDX-License-Identifier: Apache-2.0

#include "probability_statistics/discrete_probability/internal.hpp"

namespace calc_kernel {

using namespace discrete_prob_plugin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace discrete_prob_plugin_detail {

std::string trimCopy(const std::string& text) { return detail::trim(text); }

std::vector<std::string> splitTopLevelBy(const std::string& text, char separator) {
    std::vector<std::string> out;
    int paren = 0, bracket = 0;
    std::string current;
    for (char c : text) {
        if (c == '(') ++paren;
        else if (c == ')') --paren;
        else if (c == '[') ++bracket;
        else if (c == ']') --bracket;
        if (c == separator && paren == 0 && bracket == 0) {
            out.push_back(trimCopy(current));
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    out.push_back(trimCopy(current));
    return out;
}

bool parseInt(const std::string& text, long long* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    try {
        std::size_t used = 0;
        const long long value = std::stoll(t, &used);
        if (used != t.size()) return false;
        *out = value;
        return true;
    } catch (...) {
        return false;
    }
}

// Exact decimal / scientific literal parser: "0.5" -> 1/2, "1e-3" -> 1/1000.
// Only values whose numerator and denominator fit in int64 are accepted.
bool parseDecimalRational(const std::string& text, ode::Rational* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    std::size_t i = 0;
    bool neg = false;
    if (t[i] == '+' || t[i] == '-') {
        neg = t[i] == '-';
        ++i;
    }
    std::string digits;
    int fractionDigits = 0;
    bool seenDot = false;
    for (; i < t.size(); ++i) {
        const char c = t[i];
        if (c == '.') {
            if (seenDot) return false;
            seenDot = true;
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            digits.push_back(c);
            if (seenDot) ++fractionDigits;
        } else {
            break;
        }
    }
    if (digits.empty()) return false;
    long long exponent = 0;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        ++i;
        bool expNeg = false;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
            expNeg = t[i] == '-';
            ++i;
        }
        if (i >= t.size()) return false;
        long long e = 0;
        for (; i < t.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(t[i]))) return false;
            e = e * 10 + (t[i] - '0');
            if (e > 400) return false;
        }
        exponent = expNeg ? -e : e;
    } else if (i != t.size()) {
        return false;
    }
    long long num = 0;
    for (char c : digits) {
        if (num > (std::numeric_limits<long long>::max() - 9) / 10) return false;
        num = num * 10 + (c - '0');
    }
    const long long scale = exponent - fractionDigits;
    long long den = 1;
    if (scale >= 0) {
        for (long long k = 0; k < scale; ++k) {
            if (num > std::numeric_limits<long long>::max() / 10) return false;
            num *= 10;
        }
    } else {
        for (long long k = 0; k < -scale; ++k) {
            if (den > std::numeric_limits<long long>::max() / 10) return false;
            den *= 10;
        }
    }
    *out = ode::Rational(neg ? -num : num, den);
    return true;
}

bool toSafeInt(long long v, int* out, int minValue, int maxValue) {
    if (!out) return false;
    if (v < minValue || v > maxValue) return false;
    *out = static_cast<int>(v);
    return true;
}

bool parseRational(const std::string& text, ode::Rational* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    const std::size_t slash = t.find('/');
    try {
        if (slash == std::string::npos) {
            return parseDecimalRational(t, out);
        }
        std::size_t used = 0;
        const long long num = std::stoll(t.substr(0, slash), &used);
        if (used != slash) return false;
        const std::string denominator = t.substr(slash + 1);
        const long long den = std::stoll(denominator, &used);
        if (used != denominator.size() || den == 0) return false;
        *out = ode::Rational(num, den);
        return true;
    } catch (...) {
        return false;
    }
}

// The body between the first '(' and the final ')', or the whole text.
std::string callBody(const std::string& expression) {
    const std::size_t open = expression.find('(');
    if (open == std::string::npos) return trimCopy(expression);
    if (expression.empty() || expression.back() != ')') return trimCopy(expression);
    return trimCopy(expression.substr(open + 1, expression.size() - open - 2));
}

std::vector<long long> parseIntList(const std::string& text) {
    std::vector<long long> values;
    for (const auto& part : splitTopLevelBy(text, ',')) {
        long long value = 0;
        if (!parseInt(part, &value)) return {};
        values.push_back(value);
    }
    return values;
}

std::vector<ode::Rational> parseRationalList(const std::string& text) {
    std::vector<ode::Rational> values;
    for (const auto& part : splitTopLevelBy(text, ',')) {
        ode::Rational value;
        if (!parseRational(part, &value)) return {};
        values.push_back(value);
    }
    return values;
}

bool parseDouble(const std::string& text, double* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    try {
        std::size_t used = 0;
        const double value = std::stod(t, &used);
        if (used != t.size() || !std::isfinite(value)) return false;
        *out = value;
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<double> parseDoubleList(const std::string& text) {
    std::vector<double> values;
    for (const auto& part : splitTopLevelBy(text, ',')) {
        double value = 0.0;
        if (!parseDouble(part, &value)) return {};
        values.push_back(value);
    }
    return values;
}

// Twelve significant digits keeps a numeric result readable without pretending
// to more precision than a double carries.
std::string numberText(double value) {
    std::ostringstream out;
    out << std::setprecision(12) << value;
    return out.str();
}

bool parseEdge(const std::string& text, EdgeText* edge) {
    if (!edge) return false;
    const std::size_t colon = text.find(':');
    const std::string vertices = colon == std::string::npos
                                     ? text
                                     : text.substr(0, colon);
    const std::size_t dash = vertices.find('-', 1);
    if (dash == std::string::npos) return false;
    long long from = 0, to = 0;
    if (!parseInt(vertices.substr(0, dash), &from) ||
        !parseInt(vertices.substr(dash + 1), &to))
        return false;
    int fromI = 0, toI = 0;
    if (!toSafeInt(from, &fromI, 0, 8192) || !toSafeInt(to, &toI, 0, 8192))
        return false;
    long long weight = 1;
    if (colon != std::string::npos && !parseInt(text.substr(colon + 1), &weight))
        return false;
    edge->from = fromI;
    edge->to = toI;
    edge->weight = weight;
    return true;
}

bool parseEdgeList(const std::string& text, std::vector<EdgeText>* edges) {
    if (!edges) return false;
    edges->clear();
    const std::string t = trimCopy(text);
    if (t.empty()) return true;
    for (const auto& part : splitTopLevelBy(t, ',')) {
        EdgeText edge;
        if (!parseEdge(part, &edge)) return false;
        edges->push_back(edge);
    }
    return true;
}

std::string rationalText(const ode::Rational& value) {
    return ode::rationalToString(value);
}

std::string joinEdges(const std::vector<EdgeText>& edges) {
    std::string text;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        if (i) text += ",";
        text += std::to_string(edges[i].from) + "-" + std::to_string(edges[i].to);
        if (edges[i].weight != 1)
            text += ":" + std::to_string(edges[i].weight);
    }
    return text;
}

SolveOutcome plainOutcome(const SolveRequest& req, const std::string& expr,
                          const std::string& latex) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    out.result_expr = expr;
    out.result_latex = latex;
    out.result_ir = req.input_ir;
    return out;
}

} // namespace discrete_prob_plugin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
