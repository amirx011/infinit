// infinit — foundational Euclidean and analytic geometry workbenches.
//
// The algorithms and the mandatory identities follow the Phase 1 reference
// table: SymPy's exact geometry model (the differential-test oracle), Fuller &
// Tarwater for the analytic derivations, Coxeter & Greitzer for triangle
// centres, the Euler line and radical axes, and Evan Chen's EGMO for the
// structured Euclidean steps.  Every reported number is either exact or a
// labelled decimal of an exact expression; every result carries machine-checked
// identities.
// SPDX-License-Identifier: Apache-2.0
#include "geometry/plane/internal.hpp"

#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_plane_detail {

std::string lowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return text;
}

// Closest point on segment AB to P and the exact distance |P-Q|.
Ex closestOnSegment(const geom::Vec2Ex& p, const geom::Vec2Ex& a,
                    const geom::Vec2Ex& b, geom::Vec2Ex* q, bool* atEndpoint) {
    const geom::Vec2Ex ab = geom::sub2(b, a);
    const geom::Vec2Ex ap = geom::sub2(p, a);
    const Ex len2 = simplifyStrong(geom::normSq2(ab));
    if (geom::isZeroEx(len2)) {
        *q = a;
        if (atEndpoint) *atEndpoint = true;
        return simplifyStrong(geom::norm2(ap));
    }
    Ex dot = simplifyStrong(geom::dot2(ap, ab));
    Ex t = nullptr;
    if (geom::signOfEx(dot) <= 0) {
        t = Num(0);
        *q = a;
        if (atEndpoint) *atEndpoint = true;
    } else {
        const Ex excess = simplifyStrong(Add(dot, Mul(Num(-1), len2)));
        if (geom::signOfEx(excess) >= 0) {
            t = Num(1);
            *q = b;
            if (atEndpoint) *atEndpoint = true;
        } else {
            t = simplifyStrong(Mul(dot, Pow(len2, Num(-1))));
            *q = {simplifyStrong(Add(a.x, Mul(t, ab.x))),
                  simplifyStrong(Add(a.y, Mul(t, ab.y)))};
            if (atEndpoint) *atEndpoint = false;
        }
    }
    (void)t;
    return simplifyStrong(geom::norm2(geom::sub2(p, *q)));
}

geom::Vec2Ex parsePoint2(const TopicRequest& req, const std::string& xKey,
                         const std::string& yKey, const std::string& dx,
                         const std::string& dy) {
    return {geom::parseCoord(req, xKey, dx),
            geom::parseCoord(req, yKey, dy)};
}

}  // namespace geometry_plane_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

}  // namespace ode
