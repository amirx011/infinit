// Infinit Lab — projective and 2D geometry workbenches: algebra implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

// ---------------------------------------------------------------- algebra
Ex detEx(std::vector<std::vector<Ex>> m) {
    const int n = static_cast<int>(m.size());
    if (n == 0) return Num(1);
    Ex sign = Num(1);
    Ex previous = Num(1);
    for (int k = 0; k + 1 < n; ++k) {
        if (geom::isZeroEx(m[static_cast<size_t>(k)][static_cast<size_t>(k)])) {
            int swap = -1;
            for (int i = k + 1; i < n; ++i) {
                if (!geom::isZeroEx(
                        m[static_cast<size_t>(i)][static_cast<size_t>(k)])) {
                    swap = i;
                    break;
                }
            }
            if (swap < 0) return Num(0);
            std::swap(m[static_cast<size_t>(k)], m[static_cast<size_t>(swap)]);
            sign = Mul(Num(-1), sign);
        }
        const Ex pivot = m[static_cast<size_t>(k)][static_cast<size_t>(k)];
        for (int i = k + 1; i < n; ++i) {
            for (int j = k + 1; j < n; ++j) {
                const Ex numerator = Add(
                    {Mul(m[static_cast<size_t>(i)][static_cast<size_t>(j)], pivot),
                     Mul(Num(-1),
                         Mul(m[static_cast<size_t>(i)][static_cast<size_t>(k)],
                             m[static_cast<size_t>(k)][static_cast<size_t>(j)]))});
                m[static_cast<size_t>(i)][static_cast<size_t>(j)] =
                    simplifyStrong(Mul(numerator, Pow(previous, Num(-1))));
            }
            m[static_cast<size_t>(i)][static_cast<size_t>(k)] = Num(0);
        }
        previous = pivot;
    }
    return simplifyStrong(Mul(sign, m[static_cast<size_t>(n - 1)]
                                        [static_cast<size_t>(n - 1)]));
}

std::array<std::array<Ex, 3>, 3> inverse3(
    const std::array<std::array<Ex, 3>, 3>& m, const Ex& det) {
    std::array<std::array<Ex, 3>, 3> inv{};
    const Ex scale = Pow(det, Num(-1));
    inv[0][0] = simplifyStrong(Mul(geom::det2(m[1][1], m[1][2], m[2][1], m[2][2]),
                                   scale));
    inv[0][1] = simplifyStrong(Mul(geom::det2(m[0][2], m[0][1], m[2][2], m[2][1]),
                                   scale));
    inv[0][2] = simplifyStrong(Mul(geom::det2(m[0][1], m[0][2], m[1][1], m[1][2]),
                                   scale));
    inv[1][0] = simplifyStrong(Mul(geom::det2(m[1][2], m[1][0], m[2][2], m[2][0]),
                                   scale));
    inv[1][1] = simplifyStrong(Mul(geom::det2(m[0][0], m[0][2], m[2][0], m[2][2]),
                                   scale));
    inv[1][2] = simplifyStrong(Mul(geom::det2(m[0][2], m[0][0], m[1][2], m[1][0]),
                                   scale));
    inv[2][0] = simplifyStrong(Mul(geom::det2(m[1][0], m[1][1], m[2][0], m[2][1]),
                                   scale));
    inv[2][1] = simplifyStrong(Mul(geom::det2(m[0][1], m[0][0], m[2][1], m[2][0]),
                                   scale));
    inv[2][2] = simplifyStrong(Mul(geom::det2(m[0][0], m[0][1], m[1][0], m[1][1]),
                                   scale));
    return inv;
}

// Exact Gauss-Jordan elimination.  Coefficients are rationals in practice, so
// the divisions close; a singular system is reported instead of guessed.
bool solveLinearSystem(std::vector<std::vector<Ex>> a, std::vector<Ex> b,
                       std::vector<Ex>* x) {
    const int n = static_cast<int>(a.size());
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        for (int row = col; row < n; ++row) {
            if (!geom::isZeroEx(a[static_cast<size_t>(row)]
                                 [static_cast<size_t>(col)])) {
                pivot = row;
                break;
            }
        }
        if (pivot < 0) return false;
        if (pivot != col) {
            std::swap(a[static_cast<size_t>(pivot)],
                      a[static_cast<size_t>(col)]);
            std::swap(b[static_cast<size_t>(pivot)],
                      b[static_cast<size_t>(col)]);
        }
        const Ex pv = a[static_cast<size_t>(col)][static_cast<size_t>(col)];
        for (int row = 0; row < n; ++row) {
            if (row == col) continue;
            if (geom::isZeroEx(a[static_cast<size_t>(row)]
                                [static_cast<size_t>(col)]))
                continue;
            const Ex factor = simplifyStrong(
                Mul(a[static_cast<size_t>(row)][static_cast<size_t>(col)],
                    Pow(pv, Num(-1))));
            for (int c = col; c < n; ++c) {
                a[static_cast<size_t>(row)][static_cast<size_t>(c)] =
                    simplifyStrong(Add(
                        {a[static_cast<size_t>(row)][static_cast<size_t>(c)],
                         Mul(Num(-1),
                             Mul(factor, a[static_cast<size_t>(col)]
                                          [static_cast<size_t>(c)]))}));
            }
            b[static_cast<size_t>(row)] = simplifyStrong(
                Add({b[static_cast<size_t>(row)],
                     Mul(Num(-1), Mul(factor, b[static_cast<size_t>(col)]))}));
        }
    }
    x->assign(static_cast<size_t>(n), Num(0));
    for (int i = 0; i < n; ++i) {
        (*x)[static_cast<size_t>(i)] = simplifyStrong(
            Mul(b[static_cast<size_t>(i)],
                Pow(a[static_cast<size_t>(i)][static_cast<size_t>(i)],
                    Num(-1))));
    }
    return true;
}

// The homography with h33 = 1 through four point correspondences.  Each pair
// (x, y) -> (u, v) contributes two rows of the 8x8 system.
bool homographyFromCorrespondences(const std::vector<Vec2>& src,
                                   const std::vector<Vec2>& dst,
                                   std::array<std::array<Ex, 3>, 3>* h) {
    std::vector<std::vector<Ex>> a;
    std::vector<Ex> b;
    a.reserve(8);
    b.reserve(8);
    for (size_t k = 0; k < 4; ++k) {
        const Ex x = src[k].x, y = src[k].y;
        const Ex u = dst[k].x, v = dst[k].y;
        a.push_back({x, y, Num(1), Num(0), Num(0), Num(0),
                     simplifyStrong(Mul(Num(-1), Mul(u, x))),
                     simplifyStrong(Mul(Num(-1), Mul(u, y)))});
        b.push_back(u);
        a.push_back({Num(0), Num(0), Num(0), x, y, Num(1),
                     simplifyStrong(Mul(Num(-1), Mul(v, x))),
                     simplifyStrong(Mul(Num(-1), Mul(v, y)))});
        b.push_back(v);
    }
    std::vector<Ex> sol;
    if (!solveLinearSystem(a, b, &sol) || sol.size() != 8) return false;
    *h = {{{sol[0], sol[1], sol[2]},
           {sol[3], sol[4], sol[5]},
           {sol[6], sol[7], Num(1)}}};
    return true;
}

bool matrixIsIdentity(const std::array<std::array<Ex, 3>, 3>& a,
                      const std::array<std::array<Ex, 3>, 3>& b) {
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            Ex sum = Num(0);
            for (int k = 0; k < 3; ++k)
                sum = Add({sum, Mul(a[static_cast<size_t>(i)]
                                        [static_cast<size_t>(k)],
                                    b[static_cast<size_t>(k)]
                                     [static_cast<size_t>(j)])});
            const Ex target = i == j ? Num(1) : Num(0);
            if (!geom::isZeroEx(Add({sum, Mul(Num(-1), target)})))
                return false;
        }
    }
    return true;
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
