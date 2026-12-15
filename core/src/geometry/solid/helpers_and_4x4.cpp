// Infinit Lab — 3D geometry workbenches: helpers_and_4x4 implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/solid/internal.hpp"

namespace ode {

using namespace geometry_3d_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_3d_detail {

std::string lowerText(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return text;
}

// ---------------------------------------------------------------- 4x4 exact
Ex det4(const std::array<std::array<Ex, 4>, 4>& m) {
    Ex sum = Num(0);
    for (int c = 0; c < 4; ++c) {
        std::array<std::array<Ex, 3>, 3> minor{};
        for (int row = 1; row < 4; ++row) {
            int col = 0;
            for (int k = 0; k < 4; ++k) {
                if (k == c) continue;
                minor[static_cast<size_t>(row - 1)][static_cast<size_t>(col++)] =
                    m[static_cast<size_t>(row)][static_cast<size_t>(k)];
            }
        }
        Ex term = Mul(m[0][static_cast<size_t>(c)], geom::det3(minor));
        if (c % 2 != 0) term = Mul(Num(-1), term);
        sum = Add(sum, term);
    }
    return simplifyStrong(sum);
}

// Solves the 4x4 linear system A x = b by Cramer's rule.
bool solve4x4(const std::array<std::array<Ex, 4>, 4>& A,
              const std::array<Ex, 4>& b, std::array<Ex, 4>* out) {
    const Ex det = det4(A);
    if (geom::isZeroEx(det)) return false;
    const Ex invDet = Pow(det, Num(-1));
    for (int col = 0; col < 4; ++col) {
        auto M = A;
        for (int row = 0; row < 4; ++row) {
            M[static_cast<size_t>(row)][static_cast<size_t>(col)] =
                b[static_cast<size_t>(row)];
        }
        (*out)[static_cast<size_t>(col)] =
            simplifyStrong(Mul(det4(M), invDet));
    }
    return true;
}

} // namespace geometry_3d_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
