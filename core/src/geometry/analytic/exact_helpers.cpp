// Infinit Lab — linear-algebra, conic, quadric and least-squares geometry: exact_helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

// ------------------------------------------------------------- exact helpers
bool rationalOf(const Ex& e, Rational* out) {
    Ex s = simplifyStrong(e);
    if (!s || !s->isNum()) return false;
    *out = s->num;
    return true;
}

int ratSign(const Rational& r) {
    if (r.n > 0) return 1;
    if (r.n < 0) return -1;
    return 0;
}

std::string ratText(const Rational& r) { return toPlain(Num(r)); }

Ex requireRational(const TopicRequest& req, const std::string& key,
                   const std::string& fallback) {
    Ex e = geom::parseCoord(req, key, fallback);
    Rational r;
    if (!rationalOf(e, &r))
        throw EngineError("geom_nonrational_coefficient",
                          "the classification needs rational coefficients",
                          key);
    return e;
}

std::vector<Ex> parseScalarList(const std::string& raw,
                                const std::string& key) {
    std::vector<Ex> out;
    for (const std::string& token : geom::listTokens(raw)) {
        Ex e = simplify(parseExpr(token));
        if (!e) throw EngineError("bad_characters", "invalid matrix entry", key);
        geom::requireNumericEntry(e, key);
        out.push_back(e);
    }
    return out;
}

Ex listValue(const TopicRequest& req, const std::string& key,
             const std::string& fallback) {
    const std::string raw = req.text(key, fallback);
    Ex e = simplify(parseExpr(raw));
    if (!e) throw EngineError("bad_characters", "invalid expression", key);
    return e;
}

std::vector<Ex> parseCoordinateList(const TopicRequest& req,
                                    const std::string& key,
                                    const std::string& fallback) {
    const std::string raw = req.text(key, fallback);
    std::vector<Ex> out;
    for (const std::string& token : geom::listTokens(raw)) {
        Ex e = simplify(parseExpr(token));
        if (!e) throw EngineError("bad_characters", "invalid data point", key);
        geom::requireNumericEntry(e, key);
        out.push_back(e);
    }
    return out;
}

std::string mat2Text(const Ex& a, const Ex& b, const Ex& c, const Ex& d) {
    return "[[" + toPlain(a) + ", " + toPlain(b) + "], [" + toPlain(c) +
           ", " + toPlain(d) + "]]";
}

std::string mat3Text(const Mat3& m) {
    return "[[" + toPlain(m[0][0]) + ", " + toPlain(m[0][1]) + ", " +
           toPlain(m[0][2]) + "], [" + toPlain(m[1][0]) + ", " +
           toPlain(m[1][1]) + ", " + toPlain(m[1][2]) + "], [" +
           toPlain(m[2][0]) + ", " + toPlain(m[2][1]) + ", " +
           toPlain(m[2][2]) + "]]";
}

bool numericClose(const Ex& e, double target, double tol) {
    bool ok = false;
    const double v = geom::realValue(e, &ok);
    return ok && std::isfinite(v) && std::fabs(v - target) <= tol;
}

Ex affineX(const Ex& a, const Ex& b, const Ex& tx, const Ex& x,
           const Ex& y) {
    return simplifyStrong(Add({Mul(a, x), Mul(b, y), tx}));
}

Ex affineY(const Ex& c, const Ex& d, const Ex& ty, const Ex& x,
           const Ex& y) {
    return simplifyStrong(Add({Mul(c, x), Mul(d, y), ty}));
}

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
