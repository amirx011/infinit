// Infinit Lab — 3D geometry workbenches: solid_helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/solid/internal.hpp"

namespace ode {

using namespace geometry_3d_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_3d_detail {

// ---------------------------------------------------------------- helpers
Ex angleBetween(const geom::Vec3Ex& u, const geom::Vec3Ex& v) {
    const Ex cosine = Mul(
        geom::dot3(u, v),
        Pow(Mul(geom::norm3(u), geom::norm3(v)), Num(-1)));
    return geom::acosDegreesEx(cosine);
}

Ex planeValue(const geom::Vec3Ex& n, const Ex& d, const geom::Vec3Ex& p) {
    return simplifyStrong(Add({Mul(n.x, p.x), Mul(n.y, p.y),
                               Mul(n.z, p.z), d}));
}

geom::Vec3Ex scaledAdd(const geom::Vec3Ex& base, const Ex& k,
                       const geom::Vec3Ex& direction) {
    return {simplifyStrong(Add(base.x, Mul(k, direction.x))),
            simplifyStrong(Add(base.y, Mul(k, direction.y))),
            simplifyStrong(Add(base.z, Mul(k, direction.z)))};
}

// A plane through three points, plus the (n, d) of n . X + d = 0.
bool planeFromPoints(const geom::Vec3Ex& p1, const geom::Vec3Ex& p2,
                     const geom::Vec3Ex& p3, geom::Vec3Ex* n, Ex* d) {
    *n = geom::cross3(geom::sub3(p2, p1), geom::sub3(p3, p1));
    if (geom::isZeroEx(geom::normSq3(*n))) return false;
    *d = simplifyStrong(Mul(Num(-1), geom::dot3(*n, p1)));
    return true;
}

} // namespace geometry_3d_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
