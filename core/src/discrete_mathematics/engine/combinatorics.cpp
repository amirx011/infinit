// Infinit Lab — exact discrete mathematics engines: combinatorics implementation.
// SPDX-License-Identifier: Apache-2.0

#include "discrete_mathematics/engine/internal.hpp"

namespace infinit {
namespace discrete {

using namespace detail;

// ---------------------------------------------------------------- combinatorics
bool safeBinomial(long long n, long long k, long long* out) {
    if (!out) return false;
    if (n < 0 || k < 0) return false;
    if (k > n) {
        *out = 0;
        return true;
    }
    if (k > n - k) k = n - k;
    long long result = 1;
    for (long long i = 1; i <= k; ++i) {
        long long numerator = n - k + i;
        long long denominator = i;
        const long long g1 = gcd64(result, denominator);
        result /= g1;
        denominator /= g1;
        const long long g2 = gcd64(numerator, denominator);
        numerator /= g2;
        denominator /= g2;
        // After reducing against both factors the denominator is 1: every
        // prime factor of the remaining denominator would have to divide the
        // product, but it is coprime to both factors.
        if (denominator != 1) {
            if (result % denominator != 0) return false;
            result /= denominator;
        }
        long long next = 0;
        if (mulOverflows(result, numerator, &next)) return false;
        result = next;
    }
    *out = result;
    return true;
}

bool permutationCount(long long n, long long r, long long* out) {
    if (!out || n < 0 || r < 0) return false;
    // Choosing more items than exist leaves no arrangement, exactly as
    // C(n, k) = 0 for k > n; that is an answer, not a refusal.
    if (r > n) {
        *out = 0;
        return true;
    }
    long long result = 1;
    for (long long i = 0; i < r; ++i) {
        long long next = 0;
        if (mulOverflows(result, n - i, &next)) return false;
        result = next;
    }
    *out = result;
    return true;
}

bool multisetPermutationCount(const std::vector<long long>& counts,
                              long long* out) {
    if (!out) return false;
    long long remaining = 0;
    long long result = 1;
    for (long long c : counts) {
        if (c < 0) return false;
        if (addOverflows(remaining, c, &remaining)) return false;
    }
    for (long long c : counts) {
        long long choose = 0;
        if (!safeBinomial(remaining, c, &choose)) return false;
        if (mulOverflows(result, choose, &result)) return false;
        remaining -= c;
    }
    *out = result;
    return true;
}

bool multisetCombinationCount(long long n, long long k, long long* out) {
    if (!out || n < 0 || k < 0) return false;
    long long top = 0;
    if (addOverflows(n, k, &top) || subOverflows(top, 1, &top)) return false;
    return safeBinomial(top, k, out);
}

bool derangementCount(long long n, long long* out) {
    if (!out || n < 0) return false;
    if (n == 0) {
        *out = 1;
        return true;
    }
    if (n == 1) {
        *out = 0;
        return true;
    }
    long long prev2 = 1, prev1 = 0;
    for (long long i = 2; i <= n; ++i) {
        long long sum = 0, next = 0;
        if (addOverflows(prev1, prev2, &sum)) return false;
        if (mulOverflows(i - 1, sum, &next)) return false;
        prev2 = prev1;
        prev1 = next;
    }
    *out = prev1;
    return true;
}

bool stirlingFirstKind(long long n, long long k, long long* out) {
    if (!out || n < 0 || k < 0) return false;
    if (k > n) {
        *out = 0;
        return true;
    }
    if (n == 0) {
        *out = (k == 0) ? 1 : 0;
        return true;
    }
    // The diagonal and the first column have one-line answers; everything
    // else needs the table, and a table that large cannot hold the values.
    if (k == n || k == 1) {
        if (k == n) {
            *out = 1;
            return true;
        }
        long long factorial = 1;
        for (long long i = 2; i <= n - 1; ++i) {
            long long next = 0;
            if (mulOverflows(factorial, i, &next)) return false;
            factorial = next;
        }
        *out = (n % 2 == 0) ? -factorial : factorial;
        return true;
    }
    if (!tableIndexFits(n)) return false;
    std::vector<long long> row(static_cast<std::size_t>(n + 1), 0);
    row[0] = 1;
    for (long long i = 1; i <= n; ++i) {
        std::vector<long long> next(static_cast<std::size_t>(n + 1), 0);
        for (long long j = 1; j <= i; ++j) {
            long long a = row[static_cast<std::size_t>(j - 1)];
            long long product = 0;
            if (mulOverflows(i - 1, row[static_cast<std::size_t>(j)], &product))
                return false;
            long long value = 0;
            if (subOverflows(a, product, &value)) return false;
            next[static_cast<std::size_t>(j)] = value;
        }
        row.swap(next);
    }
    *out = row[static_cast<std::size_t>(k)];
    return true;
}

bool stirlingSecondKind(long long n, long long k, long long* out) {
    if (!out || n < 0 || k < 0) return false;
    if (k > n) {
        *out = 0;
        return true;
    }
    if (n == 0) {
        *out = (k == 0) ? 1 : 0;
        return true;
    }
    if (k == n || k == 1) {
        *out = 1;
        return true;
    }
    if (!tableIndexFits(n)) return false;
    std::vector<long long> row(static_cast<std::size_t>(n + 1), 0);
    row[0] = 1;
    for (long long i = 1; i <= n; ++i) {
        std::vector<long long> next(static_cast<std::size_t>(n + 1), 0);
        for (long long j = 1; j <= i; ++j) {
            long long product = 0;
            if (mulOverflows(j, row[static_cast<std::size_t>(j)], &product))
                return false;
            long long value = 0;
            if (addOverflows(row[static_cast<std::size_t>(j - 1)], product,
                             &value))
                return false;
            next[static_cast<std::size_t>(j)] = value;
        }
        row.swap(next);
    }
    *out = row[static_cast<std::size_t>(k)];
    return true;
}

bool bellNumber(long long n, long long* out) {
    if (!out || n < 0) return false;
    if (n == 0) {
        *out = 1;
        return true;
    }
    if (!tableIndexFits(n)) return false;
    std::vector<long long> row(static_cast<std::size_t>(n + 1), 0);
    row[0] = 1;
    long long bell = 1;
    for (long long i = 1; i <= n; ++i) {
        std::vector<long long> next(static_cast<std::size_t>(n + 1), 0);
        next[0] = row[static_cast<std::size_t>(i - 1)];
        for (long long j = 1; j <= i; ++j) {
            long long value = 0;
            if (addOverflows(next[static_cast<std::size_t>(j - 1)],
                             row[static_cast<std::size_t>(j - 1)], &value))
                return false;
            next[static_cast<std::size_t>(j)] = value;
        }
        row.swap(next);
        bell = row[0];
    }
    *out = bell;
    return true;
}

bool catalanNumber(long long n, long long* out) {
    if (!out || n < 0) return false;
    long long top = 0;
    if (mulOverflows(2, n, &top)) return false;
    long long choose = 0;
    if (!safeBinomial(top, n, &choose)) return false;
    // The Catalan number is an integer, so divide the reduced binomial.
    *out = choose / (n + 1);
    return true;
}

bool partitionNumber(long long n, long long* out) {
    if (!out || n < 0) return false;
    if (!tableIndexFits(n)) return false;
    std::vector<long long> p(static_cast<std::size_t>(n + 1), 0);
    p[0] = 1;
    for (long long i = 1; i <= n; ++i) {
        long long value = 0;
        for (long long k = 1;; ++k) {
            long long g1 = k * (3 * k - 1) / 2;
            if (g1 > i) break;
            const long long sign = (k % 2 == 1) ? 1 : -1;
            long long term = p[static_cast<std::size_t>(i - g1)];
            if (sign > 0) {
                if (addOverflows(value, term, &value)) return false;
            } else {
                if (subOverflows(value, term, &value)) return false;
            }
            const long long g2 = k * (3 * k + 1) / 2;
            if (g2 <= i) {
                term = p[static_cast<std::size_t>(i - g2)];
                if (sign > 0) {
                    if (addOverflows(value, term, &value)) return false;
                } else {
                    if (subOverflows(value, term, &value)) return false;
                }
            }
        }
        p[static_cast<std::size_t>(i)] = value;
    }
    *out = p[static_cast<std::size_t>(n)];
    return true;
}

bool partitionsIntoDistinctParts(long long n, long long* out) {
    if (!out || n < 0) return false;
    if (!tableIndexFits(n)) return false;
    // 0/1 knapsack: each part 1..n is used at most once.
    std::vector<long long> p(static_cast<std::size_t>(n + 1), 0);
    p[0] = 1;
    for (long long part = 1; part <= n; ++part) {
        for (long long s = n; s >= part; --s) {
            if (addOverflows(p[static_cast<std::size_t>(s)],
                             p[static_cast<std::size_t>(s - part)],
                             &p[static_cast<std::size_t>(s)])) {
                return false;
            }
        }
    }
    *out = p[static_cast<std::size_t>(n)];
    return true;
}

bool partitionsIntoOddParts(long long n, long long* out) {
    if (!out || n < 0) return false;
    if (!tableIndexFits(n)) return false;
    // Unbounded coin change over the odd parts.
    std::vector<long long> p(static_cast<std::size_t>(n + 1), 0);
    p[0] = 1;
    for (long long part = 1; part <= n; part += 2) {
        for (long long s = part; s <= n; ++s) {
            if (addOverflows(p[static_cast<std::size_t>(s)],
                             p[static_cast<std::size_t>(s - part)],
                             &p[static_cast<std::size_t>(s)])) {
                return false;
            }
        }
    }
    *out = p[static_cast<std::size_t>(n)];
    return true;
}

bool partitionsWithAtMostKParts(long long n, long long k, long long* out) {
    if (!out || n < 0 || k < 0) return false;
    if (n == 0) {
        *out = 1;
        return true;
    }
    if (k == 0) {
        // A positive integer cannot be written with no parts at all.
        *out = 0;
        return true;
    }
    if (!tableIndexFits(n)) return false;
    const long long bound = std::min(k, n);
    // Conjugation turns "at most k parts" into "parts no larger than k".
    std::vector<long long> p(static_cast<std::size_t>(n + 1), 0);
    p[0] = 1;
    for (long long part = 1; part <= bound; ++part) {
        for (long long s = part; s <= n; ++s) {
            if (addOverflows(p[static_cast<std::size_t>(s)],
                             p[static_cast<std::size_t>(s - part)],
                             &p[static_cast<std::size_t>(s)])) {
                return false;
            }
        }
    }
    *out = p[static_cast<std::size_t>(n)];
    return true;
}

bool ballotNumber(long long a, long long b, long long* out) {
    if (!out || a < 0 || b < 0) return false;
    // With more B votes than A votes every path touches the axis, so the
    // strict ballot count is zero rather than undefined.
    if (b > a) {
        *out = 0;
        return true;
    }
    long long total = 0, wrong = 0;
    if (addOverflows(a, b, &total)) return false;
    if (!safeBinomial(total, b, &total)) return false;
    if (b == 0) {
        *out = 1;
        return true;
    }
    if (!safeBinomial(a + b, b - 1, &wrong)) return false;
    return checkedSub(total, wrong, out);
}

bool inclusionExclusionUnion(const std::vector<long long>& intersection_sizes,
                             long long* out) {
    if (!out) return false;
    long long result = 0;
    for (std::size_t i = 0; i < intersection_sizes.size(); ++i) {
        const long long term = intersection_sizes[i];
        if ((i + 1) % 2 == 1) {
            if (addOverflows(result, term, &result)) return false;
        } else {
            if (subOverflows(result, term, &result)) return false;
        }
    }
    *out = result;
    return true;
}

} // namespace discrete
} // namespace infinit
