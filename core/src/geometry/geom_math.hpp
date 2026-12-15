// Infinit Lab — lightweight exact 2D/3D symbolic algebra for geometry.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "foundation/expression/expr.hpp"

#include <array>

namespace ode::geom {

struct Vec2Ex {
    Ex x, y;
};
struct Vec3Ex {
    Ex x, y, z;
};

inline bool isZeroEx(const Ex& e) {
    Ex s = simplifyStrong(e);
    return s && s->isZero();
}

inline Vec2Ex add2(const Vec2Ex& a, const Vec2Ex& b) {
    return {simplify(Add(a.x, b.x)), simplify(Add(a.y, b.y))};
}

inline Vec2Ex sub2(const Vec2Ex& a, const Vec2Ex& b) {
    return {simplify(Add(a.x, Mul(Num(-1), b.x))),
            simplify(Add(a.y, Mul(Num(-1), b.y)))};
}

inline Vec2Ex scale2(const Ex& k, const Vec2Ex& v) {
    return {simplify(Mul(k, v.x)), simplify(Mul(k, v.y))};
}

inline Ex dot2(const Vec2Ex& a, const Vec2Ex& b) {
    return simplify(Add(Mul(a.x, b.x), Mul(a.y, b.y)));
}

// Signed 2D orientation determinant: a.x*b.y - a.y*b.x.
inline Ex cross2(const Vec2Ex& a, const Vec2Ex& b) {
    return simplify(Add(Mul(a.x, b.y), Mul(Num(-1), Mul(a.y, b.x))));
}

inline Ex normSq2(const Vec2Ex& v) { return dot2(v, v); }
inline Ex norm2(const Vec2Ex& v) { return simplify(Sqrt(normSq2(v))); }

inline Vec3Ex add3(const Vec3Ex& a, const Vec3Ex& b) {
    return {simplify(Add(a.x, b.x)), simplify(Add(a.y, b.y)),
            simplify(Add(a.z, b.z))};
}

inline Vec3Ex sub3(const Vec3Ex& a, const Vec3Ex& b) {
    return {simplify(Add(a.x, Mul(Num(-1), b.x))),
            simplify(Add(a.y, Mul(Num(-1), b.y))),
            simplify(Add(a.z, Mul(Num(-1), b.z)))};
}

inline Vec3Ex scale3(const Ex& k, const Vec3Ex& v) {
    return {simplify(Mul(k, v.x)), simplify(Mul(k, v.y)),
            simplify(Mul(k, v.z))};
}

inline Ex dot3(const Vec3Ex& a, const Vec3Ex& b) {
    return simplify(Add(Mul(a.x, b.x), Mul(a.y, b.y), Mul(a.z, b.z)));
}

inline Vec3Ex cross3(const Vec3Ex& a, const Vec3Ex& b) {
    return {
        simplify(Add(Mul(a.y, b.z), Mul(Num(-1), Mul(a.z, b.y)))),
        simplify(Add(Mul(a.z, b.x), Mul(Num(-1), Mul(a.x, b.z)))),
        simplify(Add(Mul(a.x, b.y), Mul(Num(-1), Mul(a.y, b.x))))};
}

inline Ex normSq3(const Vec3Ex& v) { return dot3(v, v); }
inline Ex norm3(const Vec3Ex& v) { return simplify(Sqrt(normSq3(v))); }

inline Ex det2(const Ex& a, const Ex& b, const Ex& c, const Ex& d) {
    return simplify(Add(Mul(a, d), Mul(Num(-1), Mul(b, c))));
}

inline Ex det3(const std::array<std::array<Ex, 3>, 3>& m) {
    return simplify(Add(
        Mul(m[0][0], det2(m[1][1], m[1][2], m[2][1], m[2][2])),
        Mul(Num(-1), m[0][1], det2(m[1][0], m[1][2], m[2][0], m[2][2])),
        Mul(m[0][2], det2(m[1][0], m[1][1], m[2][0], m[2][1]))));
}

struct Solve2Result {
    bool unique = false;
    Ex det, x, y;
};

// Solves a1*x + b1*y = c1, a2*x + b2*y = c2 exactly.
inline Solve2Result solve2x2(const Ex& a1, const Ex& b1, const Ex& c1,
                             const Ex& a2, const Ex& b2, const Ex& c2) {
    Solve2Result out;
    out.det = simplifyStrong(det2(a1, b1, a2, b2));
    if (isZeroEx(out.det)) return out;
    out.unique = true;
    const Ex invDet = Pow(out.det, Num(-1));
    out.x = simplifyStrong(Mul(det2(c1, b1, c2, b2), invDet));
    out.y = simplifyStrong(Mul(det2(a1, c1, a2, c2), invDet));
    return out;
}

struct Solve3Result {
    bool unique = false;
    Ex det;
    Vec3Ex sol;
};

// Solves A * x = b (3x3) exactly via Cramer's rule.
inline Solve3Result solve3x3(const std::array<std::array<Ex, 3>, 3>& A,
                             const std::array<Ex, 3>& b) {
    Solve3Result out;
    out.det = simplifyStrong(det3(A));
    if (isZeroEx(out.det)) return out;
    auto repCol = [&](int col) {
        auto M = A;
        for (int r = 0; r < 3; ++r) M[r][col] = b[r];
        return det3(M);
    };
    out.unique = true;
    const Ex invDet = Pow(out.det, Num(-1));
    out.sol = {simplifyStrong(Mul(repCol(0), invDet)),
               simplifyStrong(Mul(repCol(1), invDet)),
               simplifyStrong(Mul(repCol(2), invDet))};
    return out;
}

}  // namespace ode::geom
