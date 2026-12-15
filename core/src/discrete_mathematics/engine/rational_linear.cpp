// Infinit Lab — exact discrete mathematics engines: rational_linear implementation.
// SPDX-License-Identifier: Apache-2.0

#include "discrete_mathematics/engine/internal.hpp"

namespace infinit {
namespace discrete {

using namespace detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

// Solve A x = b exactly.  Returns false for a singular system.
bool solveRationalSystem(Matrix a, std::vector<Rational> b,
                         std::vector<Rational>* x) {
    const std::size_t n = a.size();
    if (n == 0 || a[0].size() != n || b.size() != n) return false;
    for (std::size_t col = 0; col < n; ++col) {
        std::size_t pivot = col;
        while (pivot < n && a[pivot][col].isZero()) ++pivot;
        if (pivot == n) return false;
        if (pivot != col) {
            std::swap(a[pivot], a[col]);
            std::swap(b[pivot], b[col]);
        }
        const Rational inv = a[col][col].inv();
        for (std::size_t j = col; j < n; ++j) a[col][j] = a[col][j] * inv;
        b[col] = b[col] * inv;
        for (std::size_t row = 0; row < n; ++row) {
            if (row == col || a[row][col].isZero()) continue;
            const Rational factor = a[row][col];
            for (std::size_t j = col; j < n; ++j)
                a[row][j] = a[row][j] - factor * a[col][j];
            b[row] = b[row] - factor * b[col];
        }
    }
    *x = std::move(b);
    return true;
}

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace discrete
} // namespace infinit
