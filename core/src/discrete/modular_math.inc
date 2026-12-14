// Fragment of discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.

using ode::Rational;
using ode::mulOverflows;
using ode::addOverflows;
using ode::subOverflows;

bool checkedAdd(long long a, long long b, long long* out) {
    return !addOverflows(a, b, out);
}
bool checkedSub(long long a, long long b, long long* out) {
    return !subOverflows(a, b, out);
}
bool checkedMul(long long a, long long b, long long* out) {
    return !mulOverflows(a, b, out);
}

// Every table below is indexed by a caller-supplied n.  Sizing a vector with
// n + 1 is undefined once n reaches LLONG_MAX, and a huge n would ask the
// allocator for terabytes either way.  The cap keeps the request finite; the
// tables themselves still refuse the first value that leaves int64.
constexpr long long kMaxTableSize = 1LL << 16;

bool tableIndexFits(long long n) {
    return n >= 0 && n < kMaxTableSize;
}

// Graph routines size several vectors by the vertex count and several of them
// recurse per vertex.  A caller can pass any int, so a huge count must be
// refused before it reaches the allocator or the call stack.
constexpr int kMaxGraphVertices = 1 << 13;
constexpr std::size_t kMaxRelationSize = 512;
// Held–Karp needs 2^n words; above twenty vertices the table, not the answer,
// is the expensive part.
constexpr int kMaxHamiltonianVertices = 20;

bool graphSizeFits(int n) { return n > 0 && n <= kMaxGraphVertices; }

int popcount32(unsigned value) {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_popcount(value);
#else
    int count = 0;
    while (value != 0) { value &= value - 1; ++count; }
    return count;
#endif
}

long long floorSqrt(unsigned long long n) {
    unsigned long long r = static_cast<unsigned long long>(std::sqrt(static_cast<double>(n)));
    while ((r + 1) * (r + 1) <= n) ++r;
    while (r * r > n) --r;
    return static_cast<long long>(r);
}

std::vector<long long> divisorsOf(long long n) {
    std::vector<long long> out;
    if (n == 0) return {0};
    if (n < 0) n = -n;
    const long long r = floorSqrt(static_cast<unsigned long long>(n));
    for (long long d = 1; d <= r; ++d) {
        if (n % d != 0) continue;
        out.push_back(d);
        if (d != n / d) out.push_back(n / d);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// --------------------------------------------------------------- modular math

unsigned long long mulModUnsigned(unsigned long long a, unsigned long long b,
                                  unsigned long long m) {
    if (m == 0) return 0;
#if defined(__SIZEOF_INT128__)
    return static_cast<unsigned long long>((__uint128_t)a * b % m);
#else
    unsigned long long result = 0;
    a %= m;
    while (b != 0) {
        if (b & 1ULL) {
            result += a;
            if (result >= m) result -= m;
        }
        a <<= 1;
        if (a >= m) a -= m;
        b >>= 1;
    }
    return result;
#endif
}

unsigned long long powModUnsigned(unsigned long long a, unsigned long long e,
                                  unsigned long long m) {
    if (m == 1) return 0;
    unsigned long long result = 1 % m;
    a %= m;
    while (e != 0) {
        if (e & 1ULL) result = mulModUnsigned(result, a, m);
        a = mulModUnsigned(a, a, m);
        e >>= 1;
    }
    return result;
}

bool isPrimeUnsigned(unsigned long long n) {
    if (n < 2) return false;
    for (unsigned long long p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL, 17ULL,
                                 19ULL, 23ULL, 29ULL, 31ULL, 37ULL}) {
        if (n % p == 0) return n == p;
    }
    unsigned long long d = n - 1;
    int s = 0;
    while ((d & 1ULL) == 0) {
        d >>= 1;
        ++s;
    }
    // Deterministic for all 64-bit inputs.
    for (unsigned long long a : {2ULL, 325ULL, 9375ULL, 28178ULL, 450775ULL,
                                 9780504ULL, 1795265022ULL}) {
        if (a % n == 0) continue;
        unsigned long long x = powModUnsigned(a, d, n);
        if (x == 1 || x == n - 1) continue;
        bool composite = true;
        for (int i = 1; i < s; ++i) {
            x = mulModUnsigned(x, x, n);
            if (x == n - 1) {
                composite = false;
                break;
            }
        }
        if (composite) return false;
    }
    return true;
}

bool millerRabinWitnessUnsigned(unsigned long long n, unsigned long long* witness) {
    if (!witness) return false;
    *witness = 0;
    if (n < 2) return false;
    for (unsigned long long p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL, 17ULL,
                                 19ULL, 23ULL, 29ULL, 31ULL, 37ULL}) {
        if (n % p == 0) {
            if (n == p) return false;
            *witness = p;
            return true;
        }
    }
    unsigned long long d = n - 1;
    int s = 0;
    while ((d & 1ULL) == 0) {
        d >>= 1;
        ++s;
    }
    for (unsigned long long a : {2ULL, 325ULL, 9375ULL, 28178ULL, 450775ULL,
                                 9780504ULL, 1795265022ULL}) {
        if (a % n == 0) continue;
        unsigned long long x = powModUnsigned(a, d, n);
        if (x == 1 || x == n - 1) continue;
        bool composite = true;
        for (int i = 1; i < s; ++i) {
            x = mulModUnsigned(x, x, n);
            if (x == n - 1) {
                composite = false;
                break;
            }
        }
        if (composite) {
            *witness = a % n;
            return true;
        }
    }
    return false;
}

unsigned long long pollardBrent(unsigned long long n) {
    if (n % 2 == 0) return 2;
    if (n % 3 == 0) return 3;
    for (unsigned long long c = 1; c < 128; ++c) {
        unsigned long long x = 2, y = 2, d = 1;
        auto f = [&](unsigned long long v) {
            return (mulModUnsigned(v, v, n) + c) % n;
        };
        while (d == 1) {
            x = f(x);
            y = f(f(y));
            const unsigned long long diff = x > y ? x - y : y - x;
            unsigned long long a = diff, b = n;
            while (b != 0) {
                const unsigned long long t = a % b;
                a = b;
                b = t;
            }
            d = a;
        }
        if (d != n) return d;
    }
    return n;
}

void factorUnsigned(unsigned long long n, std::map<unsigned long long, int>& out,
                    int depth = 0) {
    if (n == 1) return;
    if (isPrimeUnsigned(n) || depth > 80) {
        ++out[n];
        return;
    }
    const unsigned long long d = pollardBrent(n);
    if (d == 1 || d == n) {
        ++out[n];
        return;
    }
    factorUnsigned(d, out, depth + 1);
    factorUnsigned(n / d, out, depth + 1);
}

bool factorizationUnsigned(unsigned long long n,
                           std::map<unsigned long long, int>* out) {
    if (n == 0) return false;
    out->clear();
    factorUnsigned(n, *out);
    return true;
}

