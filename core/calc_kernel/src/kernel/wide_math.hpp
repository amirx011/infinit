// infinit — 128-bit helpers shared by the calc bridge and its tests.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>

namespace calc_kernel {
namespace detail {

#if defined(__SIZEOF_INT128__)
using Wide = __int128;

// Return the magnitude in unsigned arithmetic so INT128_MIN cannot overflow
// on negation (and no conversion back to signed is needed).
inline unsigned __int128 absWide(Wide x) {
    return x < 0 ? (unsigned __int128)0 - (unsigned __int128)x
                 : (unsigned __int128)x;
}

inline unsigned __int128 gcdWide(Wide a, Wide b) {
    unsigned __int128 ua = absWide(a), ub = absWide(b);
    while (ub != 0) {
        const unsigned __int128 t = ua % ub;
        ua = ub;
        ub = t;
    }
    return ua;
}
#endif

} // namespace detail
} // namespace calc_kernel
