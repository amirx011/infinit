// Infinit Lab — projective and 2D geometry workbenches: parsing implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

// ---------------------------------------------------------------- parsing
std::vector<Ex> parseNumbers(const std::string& raw, const std::string& key) {
    std::vector<Ex> out;
    for (const std::string& token : geom::listTokens(raw)) {
        Ex e = simplify(parseExpr(token));
        if (!e) throw EngineError("geom_bad_data", "invalid number", key);
        geom::requireNumericEntry(e, key);
        out.push_back(e);
    }
    return out;
}

std::vector<Vec2> parsePoints(const std::string& raw, const std::string& key) {
    const std::vector<Ex> numbers = parseNumbers(raw, key);
    if (numbers.empty() || numbers.size() % 2 != 0)
        throw EngineError("geom_bad_data",
                          "a point list needs an even number of coordinates",
                          key);
    std::vector<Vec2> out;
    for (size_t i = 0; i + 1 < numbers.size(); i += 2)
        out.push_back({numbers[i], numbers[i + 1]});
    return out;
}

Vec2 parsePoint(const TopicRequest& req, const std::string& key,
                const std::string& fallback) {
    const std::vector<Ex> v = parseNumbers(req.listText(key, fallback), key);
    if (v.size() != 2)
        throw EngineError("geom_bad_data", "a point needs two coordinates", key);
    return {v[0], v[1]};
}

std::array<std::array<Ex, 3>, 3> parseMatrix3(const std::string& raw,
                                              const std::string& key) {
    const std::vector<Ex> v = parseNumbers(raw, key);
    if (v.size() != 9)
        throw EngineError("geom_bad_matrix", "a 3x3 matrix needs nine entries",
                          key);
    std::array<std::array<Ex, 3>, 3> m{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m[i][j] = v[static_cast<size_t>(3 * i + j)];
    return m;
}

std::string mat3Text(const std::array<std::array<Ex, 3>, 3>& m) {
    std::string out = "[[";
    for (int i = 0; i < 3; ++i) {
        if (i) out += "], [";
        for (int j = 0; j < 3; ++j) {
            if (j) out += ", ";
            out += toPlain(m[i][j]);
        }
    }
    return out + "]]";
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
