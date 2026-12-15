// Infinit Lab — linear-algebra, conic, quadric and least-squares geometry: transform_3d implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

Mat3 identity3() {
    return {{{Num(1), Num(0), Num(0)},
             {Num(0), Num(1), Num(0)},
             {Num(0), Num(0), Num(1)}}};
}

Mat3 multiply3(const Mat3& a, const Mat3& b) {
    Mat3 out;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            out[i][j] = simplifyStrong(
                Add({Mul(a[i][0], b[0][j]), Mul(a[i][1], b[1][j]),
                     Mul(a[i][2], b[2][j])}));
    return out;
}

Mat3 transpose3(const Mat3& a) {
    Mat3 out;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) out[i][j] = a[j][i];
    return out;
}

Ex det3Ex(const Mat3& m) { return simplifyStrong(geom::det3(m)); }

Mat3 rotationX(const Ex& angle) {
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    return {{{Num(1), Num(0), Num(0)},
             {Num(0), c, Mul(Num(-1), s)},
             {Num(0), s, c}}};
}

Mat3 rotationY(const Ex& angle) {
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    return {{{c, Num(0), s}, {Num(0), Num(1), Num(0)}, {Mul(Num(-1), s), Num(0), c}}};
}

Mat3 rotationZ(const Ex& angle) {
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    return {{{c, Mul(Num(-1), s), Num(0)}, {s, c, Num(0)}, {Num(0), Num(0), Num(1)}}};
}

Mat3 axisRotation(const Ex& ax, const Ex& ay, const Ex& az, const Ex& angle) {
    const Ex norm = simplifyStrong(Sqrt(Add({geom::sq(ax), geom::sq(ay),
                                             geom::sq(az)})));
    if (geom::isZeroEx(norm))
        throw EngineError("geom_bad_axis", "the rotation axis is zero", "axis");
    const Ex ux = simplifyStrong(Mul(ax, Pow(norm, Num(-1))));
    const Ex uy = simplifyStrong(Mul(ay, Pow(norm, Num(-1))));
    const Ex uz = simplifyStrong(Mul(az, Pow(norm, Num(-1))));
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    const Ex t = simplifyStrong(Add({Num(1), Mul(Num(-1), c)}));
    return {{
        {simplifyStrong(Add({c, Mul(t, geom::sq(ux))})),
         simplifyStrong(Add({Mul(t, Mul(ux, uy)), Mul(Num(-1), Mul(s, uz))})),
         simplifyStrong(Add({Mul(t, Mul(ux, uz)), Mul(s, uy)}))},
        {simplifyStrong(Add({Mul(t, Mul(ux, uy)), Mul(s, uz)})),
         simplifyStrong(Add({c, Mul(t, geom::sq(uy))})),
         simplifyStrong(Add({Mul(t, Mul(uy, uz)), Mul(Num(-1), Mul(s, ux))}))},
        {simplifyStrong(Add({Mul(t, Mul(ux, uz)), Mul(Num(-1), Mul(s, uy))})),
         simplifyStrong(Add({Mul(t, Mul(uy, uz)), Mul(s, ux)})),
         simplifyStrong(Add({c, Mul(t, geom::sq(uz))}))},
    }};
}

Mat3 parseMatrix3(const std::string& raw) {
    const std::vector<Ex> v = parseScalarList(raw, "m");
    if (v.size() != 9 && v.size() != 12 && v.size() != 16)
        throw EngineError("geom_bad_matrix", "expected 9, 12 or 16 entries",
                          "m");
    const int stride = v.size() == 9 ? 3 : 4;
    Mat3 m;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = v[static_cast<size_t>(i * stride + j)];
    return m;
}

std::string quaternionText(double w, double x, double y, double z) {
    std::ostringstream o;
    o << std::setprecision(6) << "(" << w << ", " << x << ", " << y << ", "
      << z << ")";
    return o.str();
}

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
