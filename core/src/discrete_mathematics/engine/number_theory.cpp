// infinit — exact discrete mathematics engines: number_theory implementation.
// SPDX-License-Identifier: Apache-2.0

#include "discrete_mathematics/engine/internal.hpp"

namespace infinit {
namespace discrete {

using namespace detail;

// ---------------------------------------------------------------- number theory
long long gcd64(long long a, long long b) {
    unsigned long long ua = a < 0 ? 0ULL - static_cast<unsigned long long>(a)
                                  : static_cast<unsigned long long>(a);
    unsigned long long ub = b < 0 ? 0ULL - static_cast<unsigned long long>(b)
                                  : static_cast<unsigned long long>(b);
    while (ub != 0) {
        const unsigned long long t = ua % ub;
        ua = ub;
        ub = t;
    }
    return ua > static_cast<unsigned long long>(std::numeric_limits<long long>::max())
               ? std::numeric_limits<long long>::max()
               : static_cast<long long>(ua);
}

bool extendedGcd(long long a, long long b, long long* g, long long* x,
                 long long* y) {
    long long old_r = a, r = b;
    long long old_s = 1, s = 0;
    long long old_t = 0, t = 1;
    while (r != 0) {
        const long long q = old_r / r;
        long long prod = 0, next = 0;
        if (mulOverflows(q, r, &prod)) return false;
        if (subOverflows(old_r, prod, &next)) return false;
        old_r = r;
        r = next;
        if (mulOverflows(q, s, &prod)) return false;
        if (subOverflows(old_s, prod, &next)) return false;
        old_s = s;
        s = next;
        if (mulOverflows(q, t, &prod)) return false;
        if (subOverflows(old_t, prod, &next)) return false;
        old_t = t;
        t = next;
    }
    if (old_r < 0) {
        if (old_r == std::numeric_limits<long long>::min()) return false;
        old_r = -old_r;
        old_s = -old_s;
        old_t = -old_t;
    }
    if (g) *g = old_r;
    if (x) *x = old_s;
    if (y) *y = old_t;
    return true;
}

bool modPow(long long base, unsigned long long exponent, long long modulus,
            long long* out) {
    if (!out || modulus <= 0) return false;
    const long long normalized = ((base % modulus) + modulus) % modulus;
    *out = static_cast<long long>(
        powModUnsigned(static_cast<unsigned long long>(normalized), exponent,
                       static_cast<unsigned long long>(modulus)));
    return true;
}

bool modMultiply(long long a, long long b, long long m, long long* out) {
    if (!out || m <= 0) return false;
    const long long normalA = ((a % m) + m) % m;
    const long long normalB = ((b % m) + m) % m;
    *out = static_cast<long long>(
        mulModUnsigned(static_cast<unsigned long long>(normalA),
                       static_cast<unsigned long long>(normalB),
                       static_cast<unsigned long long>(m)));
    return true;
}

bool modInverse(long long a, long long m, long long* out) {
    if (!out || m <= 0) return false;
    if (m == 1) {
        *out = 0;
        return true;
    }
    long long normalized = ((a % m) + m) % m;
    long long g = 0, x = 0, y = 0;
    if (!extendedGcd(normalized, m, &g, &x, &y) || g != 1) return false;
    *out = ((x % m) + m) % m;
    return true;
}

bool solveLinearCongruence(long long a, long long b, long long m,
                           Congruence* out) {
    if (!out || m <= 0) return false;
    const long long g = gcd64(a, m);
    if (g == 0) return b == 0 ? (*out = {0, 1}, true) : false;
    if (b % g != 0) return false;
    const long long reduced_mod = m / g;
    long long inverse = 0;
    if (!modInverse(a / g, reduced_mod, &inverse)) return false;
    long long rhs = b / g;
    rhs %= reduced_mod;
    if (rhs < 0) rhs += reduced_mod;
    long long value = static_cast<long long>(mulModUnsigned(
        static_cast<unsigned long long>(rhs),
        static_cast<unsigned long long>(inverse),
        static_cast<unsigned long long>(reduced_mod)));
    *out = {value, reduced_mod};
    return true;
}

bool solveGeneralCRT(const std::vector<Congruence>& equations, Congruence* out) {
    if (!out || equations.empty()) return false;
    if (equations[0].mod <= 0) return false;
    long long m1 = equations[0].mod;
    long long r1 = ((equations[0].rem % m1) + m1) % m1;
    for (std::size_t i = 1; i < equations.size(); ++i) {
        const long long m2 = equations[i].mod;
        if (m2 <= 0) return false;
        const long long r2 = ((equations[i].rem % m2) + m2) % m2;
        const long long g = gcd64(m1, m2);
        long long diff = 0;
        if (subOverflows(r2, r1, &diff)) return false;
        if (diff % g != 0) return false;
        long long lcm = 0;
        if (mulOverflows(m1 / g, m2, &lcm)) return false;
        const long long m2g = m2 / g;
        long long inverse = 0;
        if (!modInverse(m1 / g, m2g, &inverse)) return false;
        long long coeff = diff / g;
        coeff %= m2g;
        if (coeff < 0) coeff += m2g;
        const long long k = static_cast<long long>(mulModUnsigned(
            static_cast<unsigned long long>(coeff),
            static_cast<unsigned long long>(inverse),
            static_cast<unsigned long long>(m2g)));
        long long term = 0;
        if (mulOverflows(k, m1, &term)) return false;
        // r1 and term are both below lcm, so the unsigned sum cannot wrap.
        const unsigned long long sum =
            static_cast<unsigned long long>(r1 % lcm) +
            static_cast<unsigned long long>(term % lcm);
        r1 = static_cast<long long>(sum % static_cast<unsigned long long>(lcm));
        m1 = lcm;
    }
    *out = {r1, m1};
    return true;
}

bool isPrime(unsigned long long n) { return isPrimeUnsigned(n); }

bool isqrtRem(uint64_t n, uint64_t* root, uint64_t* rem) {
    if (!root || !rem) return false;
    uint64_t r = static_cast<uint64_t>(std::sqrt(static_cast<long double>(n)));
    // Correct the floating approximation with division so the adjustment
    // comparisons never square a value near 2^32 and overflow uint64.
    while (r > 0 && r > n / r) --r;
    while (r < 0xFFFFFFFFULL && r + 1 <= n / (r + 1)) ++r;
    *root = r;
    *rem = n - r * r;
    return true;
}

uint64_t nextPrime(uint64_t n) {
    if (n < 2) return 2;
    if (n >= std::numeric_limits<uint64_t>::max() - 1) return 0;
    uint64_t candidate = n + 1;
    if ((candidate & 1ULL) == 0) ++candidate;
    while (candidate <= std::numeric_limits<uint64_t>::max() - 2) {
        if (isPrimeUnsigned(candidate)) return candidate;
        candidate += 2;
    }
    return 0;
}

bool fermatWilsonCheck(long long a, long long p) {
    if (p < 2 || !isPrimeUnsigned(static_cast<unsigned long long>(p)))
        return false;
    const unsigned long long P = static_cast<unsigned long long>(p);
    const unsigned long long normalized =
        static_cast<unsigned long long>(((a % p) + p) % p);
    if (normalized == 0) return false;
    if (powModUnsigned(normalized, P - 1, P) != 1) return false;
    unsigned long long fact = 1 % P;
    for (unsigned long long k = 2; k < P; ++k)
        fact = mulModUnsigned(fact, k, P);
    const unsigned long long minusOne = (P - 1) % P;
    return fact == minusOne;
}

bool millerRabinWitness(unsigned long long n, unsigned long long* witness) {
    return millerRabinWitnessUnsigned(n, witness);
}

bool factorize(long long n, std::map<long long, int>* out) {
    if (!out || n == 0 || n == std::numeric_limits<long long>::min()) return false;
    out->clear();
    if (n < 0) {
        (*out)[-1] = 1;
        n = -n;
    }
    std::map<unsigned long long, int> factors;
    if (!factorizationUnsigned(static_cast<unsigned long long>(n), &factors))
        return false;
    for (const auto& [p, e] : factors)
        (*out)[static_cast<long long>(p)] = e;
    return true;
}

bool eulerPhi(long long n, long long* out) {
    if (!out || n <= 0) return false;
    if (n == 1) {
        *out = 1;
        return true;
    }
    std::map<long long, int> factors;
    if (!factorize(n, &factors)) return false;
    long long result = 1;
    for (const auto& [p, e] : factors) {
        if (p < 0) continue;
        long long power = 1;
        for (int i = 0; i < e - 1; ++i) {
            if (mulOverflows(power, p, &power)) return false;
        }
        if (mulOverflows(result, power, &result)) return false;
        if (mulOverflows(result, p - 1, &result)) return false;
    }
    *out = result;
    return true;
}

bool carmichaelLambda(long long n, long long* out) {
    if (!out || n <= 0) return false;
    if (n == 1) {
        *out = 1;
        return true;
    }
    std::map<long long, int> factors;
    if (!factorize(n, &factors)) return false;
    long long lambda = 1;
    for (const auto& [p, e] : factors) {
        if (p < 0) continue;
        long long value = 1;
        if (p == 2 && e >= 3) {
            for (int i = 0; i < e - 2; ++i) {
                if (mulOverflows(value, 2, &value)) return false;
            }
        } else {
            for (int i = 0; i < e - 1; ++i) {
                if (mulOverflows(value, p, &value)) return false;
            }
            if (mulOverflows(value, p - 1, &value)) return false;
        }
        const long long g = gcd64(lambda, value);
        long long next = 0;
        if (mulOverflows(lambda / g, value, &next)) return false;
        lambda = next;
    }
    *out = lambda;
    return true;
}

int jacobiSymbol(long long a, long long n) {
    if (n <= 0 || n % 2 == 0) return 0;
    a %= n;
    if (a < 0) a += n;
    int result = 1;
    while (a != 0) {
        while (a % 2 == 0) {
            a /= 2;
            const long long r = n % 8;
            if (r == 3 || r == 5) result = -result;
        }
        std::swap(a, n);
        if (a % 4 == 3 && n % 4 == 3) result = -result;
        a %= n;
    }
    return n == 1 ? result : 0;
}

int legendreSymbol(long long a, long long p) {
    // Euler's criterion: a^((p-1)/2) mod p is 1 for a nonzero square, p-1 for
    // a non-residue and 0 for a = 0.  The symbol is only defined for an odd
    // prime modulus, so composite moduli report "undefined" as 0.
    if (p < 3 || p % 2 == 0 ||
        !isPrimeUnsigned(static_cast<unsigned long long>(p)))
        return 0;
    const unsigned long long P = static_cast<unsigned long long>(p);
    const long long reduced = ((a % p) + p) % p;
    if (reduced == 0) return 0;
    const unsigned long long value = powModUnsigned(
        static_cast<unsigned long long>(reduced),
        static_cast<unsigned long long>((p - 1) / 2), P);
    return value == 1 ? 1 : (value == P - 1 ? -1 : 0);
}

bool primitiveRoot(long long p, long long* out) {
    if (!out || p < 2 || !isPrimeUnsigned(static_cast<unsigned long long>(p)))
        return false;
    if (p == 2) {
        *out = 1;
        return true;
    }
    std::map<long long, int> factors;
    if (!factorize(p - 1, &factors)) return false;
    for (long long g = 2; g < p; ++g) {
        bool works = true;
        for (const auto& [q, e] : factors) {
            (void)e;
            long long value = 0;
            if (!modPow(g, static_cast<unsigned long long>((p - 1) / q), p,
                        &value)) {
                works = false;
                break;
            }
            if (value == 1) {
                works = false;
                break;
            }
        }
        if (works) {
            *out = g;
            return true;
        }
    }
    return false;
}

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

bool fibonacciPair(unsigned long long n, long long* fn, long long* fn1,
                   bool require_next) {
    long long a = 0, b = 1;
    bool started = false;
    for (unsigned long long bit = 1ULL << 63; bit != 0; bit >>= 1) {
        if (!started && (n & bit) == 0) continue;
        started = true;
        long long twoB = 0, diff = 0, c = 0;
        if (mulOverflows(b, 2, &twoB) || subOverflows(twoB, a, &diff) ||
            mulOverflows(a, diff, &c))
            return false;
        if (bit == 1 && (n & 1ULL) == 0 && !require_next) {
            // F(n+1) may overflow while F(n) still fits (F92 vs F93).
            *fn = c;
            *fn1 = 0;
            return true;
        }
        long long aa = 0, bb = 0, d = 0;
        if (mulOverflows(a, a, &aa) || mulOverflows(b, b, &bb) ||
            addOverflows(aa, bb, &d))
            return false;
        if ((n & bit) != 0) {
            a = d;
            if (addOverflows(c, d, &b)) return false;
        } else {
            a = c;
            b = d;
        }
    }
    *fn = a;
    *fn1 = b;
    return true;
}

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

bool fibonacciNumber(unsigned long long n, long long* out) {
    if (!out) return false;
    long long fn = 0, fn1 = 0;
    if (!fibonacciPair(n, &fn, &fn1, false)) return false;
    *out = fn;
    return true;
}

bool lucasNumber(unsigned long long n, long long* out) {
    if (!out) return false;
    long long fn = 0, fn1 = 0;
    if (!fibonacciPair(n, &fn, &fn1, true)) return false;
    long long two = 0;
    if (mulOverflows(2, fn1, &two) || subOverflows(two, fn, out)) return false;
    return true;
}

} // namespace discrete
} // namespace infinit
