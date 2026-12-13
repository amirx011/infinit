// Infinit Lab — exact discrete mathematics implementation.
// SPDX-License-Identifier: Apache-2.0
#include "infinit/discrete.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <set>
#include <stdexcept>
#include <utility>

namespace infinit {
namespace discrete {
namespace {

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

// ----------------------------------------------------------- rational linear

using Matrix = std::vector<std::vector<Rational>>;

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

// ------------------------------------------------------- recurrence helpers

using Poly = std::vector<Rational>;

Poly multiplyReduce(const Poly& a, const Poly& b,
                    const std::vector<Rational>& characteristic) {
    const std::size_t k = characteristic.size();
    Poly out(2 * k - 1, Rational(0));
    for (std::size_t i = 0; i < a.size() && i < k; ++i) {
        if (a[i].isZero()) continue;
        for (std::size_t j = 0; j < b.size() && j < k; ++j) {
            if (b[j].isZero()) continue;
            out[i + j] = out[i + j] + a[i] * b[j];
        }
    }
    for (std::size_t d = out.size(); d-- > k;) {
        if (out[d].isZero()) continue;
        const Rational value = out[d];
        // x^d = c0*x^(d-1) + ... + c_{k-1}*x^(d-k)
        for (std::size_t j = 0; j < k; ++j)
            out[d - 1 - j] = out[d - 1 - j] + value * characteristic[j];
    }
    out.resize(k);
    return out;
}

// Rational root extraction from an integer polynomial (ascending order).
struct Root { Rational value; int multiplicity; };

bool integerCoefficients(const Poly& p, std::vector<long long>* out) {
    long long lcm = 1;
    for (const auto& c : p) {
        if (c.isZero()) continue;
        long long next = 0;
        const long long g = gcd64(lcm, c.d);
        if (mulOverflows(lcm / g, c.d, &next)) return false;
        lcm = next;
    }
    out->clear();
    for (const auto& c : p) {
        long long scaled = 0;
        if (mulOverflows(c.n, lcm / c.d, &scaled)) return false;
        out->push_back(scaled);
    }
    return true;
}

Rational evalIntegerPoly(const std::vector<long long>& p, const Rational& x) {
    Rational value(0);
    for (std::size_t i = p.size(); i-- > 0;) value = value * x + Rational(p[i]);
    return value;
}

bool deflateIntegerPoly(std::vector<long long>* p, const Rational& root) {
    // Synthetic division of p by (x - root), exact over the rationals.
    const int n = static_cast<int>(p->size()) - 1;
    if (n < 1) return false;
    std::vector<Rational> q(static_cast<std::size_t>(n), Rational(0));
    q[n - 1] = Rational(p->back());
    for (int i = n - 1; i >= 1; --i) q[i - 1] = Rational((*p)[i]) + q[i] * root;
    const Rational remainder = Rational((*p)[0]) + q[0] * root;
    if (!remainder.isZero()) return false;
    std::vector<long long> next(static_cast<std::size_t>(n));
    long long lcm = 1;
    for (const auto& c : q) {
        const long long g = gcd64(lcm, c.d);
        long long l = 0;
        if (mulOverflows(lcm / g, c.d, &l)) return false;
        lcm = l;
    }
    for (std::size_t i = 0; i < q.size(); ++i) {
        long long v = 0;
        if (mulOverflows(q[i].n, lcm / q[i].d, &v)) return false;
        next[i] = v;
    }
    *p = std::move(next);
    return true;
}

std::vector<Root> rationalRoots(const Poly& polynomial) {
    std::vector<Root> roots;
    std::vector<long long> p;
    if (!integerCoefficients(polynomial, &p)) return roots;
    while (p.size() > 1 && p.back() == 0) p.pop_back();
    if (p.size() <= 1) return roots;
    // Strip a zero root; the closed-form builder refuses zero roots anyway,
    // but stripping keeps the rational root search meaningful.
    while (p.size() > 1 && p[0] == 0) {
        roots.push_back({Rational(0), 1});
        p.erase(p.begin());
    }
    if (p.size() <= 1) return roots;
    const long long a0 = p.front();
    const long long an = p.back();
    const std::vector<long long> numerators = divisorsOf(a0);
    const std::vector<long long> denominators = divisorsOf(an);
    for (long long num : numerators) {
        for (long long den : denominators) {
            if (den == 0) continue;
            for (int sign = -1; sign <= 1; sign += 2) {
                if (num == 0) continue;
                Rational candidate(sign * num, den);
                if (!evalIntegerPoly(p, candidate).isZero()) continue;
                int multiplicity = 0;
                while (p.size() > 1 && evalIntegerPoly(p, candidate).isZero() &&
                       deflateIntegerPoly(&p, candidate)) {
                    ++multiplicity;
                }
                if (multiplicity > 0) roots.push_back({candidate, multiplicity});
                if (p.size() <= 2) break;
            }
            if (p.size() <= 2) break;
        }
        if (p.size() <= 2) break;
    }
    if (p.size() == 2) {
        roots.push_back({Rational(-p[0], p[1]), 1});
    }
    return roots;
}

bool rationalRootsComplete(const std::vector<Root>& roots, int degree) {
    int total = 0;
    for (const auto& r : roots) total += r.multiplicity;
    return total == degree;
}

ode::Ex powN(const ode::Ex& base, int power) {
    if (power <= 0) return ode::Num(1);
    return ode::Pow(base, ode::Num(power));
}

} // namespace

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
    // The Legendre symbol is only defined for an odd prime modulus.  Returning
    // the Jacobi value for a composite would silently answer a different
    // question, so report "undefined" as 0 instead.
    if (p < 3 || p % 2 == 0 ||
        !isPrimeUnsigned(static_cast<unsigned long long>(p)))
        return 0;
    return jacobiSymbol(a % p, p);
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

namespace {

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

} // namespace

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

// ---------------------------------------------------------------- recurrences

bool linearRecurrenceNth(const std::vector<Rational>& coefficients,
                         const std::vector<Rational>& initial,
                         unsigned long long n, Rational* out) {
    if (!out || coefficients.empty() || initial.size() != coefficients.size())
        return false;
    const std::size_t k = coefficients.size();
    if (n < k) {
        *out = initial[static_cast<std::size_t>(n)];
        return true;
    }
    try {
        Poly result(k, Rational(0));
        result[0] = Rational(1);
        Poly base(k, Rational(0));
        if (k == 1)
            base[0] = coefficients[0];
        else
            base[1] = Rational(1);
        unsigned long long exponent = n;
        while (exponent != 0) {
            if (exponent & 1ULL)
                result = multiplyReduce(result, base, coefficients);
            exponent >>= 1;
            if (exponent != 0) base = multiplyReduce(base, base, coefficients);
        }
        Rational value(0);
        for (std::size_t i = 0; i < k; ++i)
            value = value + result[i] * initial[i];
        *out = value;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

ClosedForm solveLinearRecurrence(const std::vector<Rational>& coefficients,
                                 const std::vector<Rational>& initial) {
    ClosedForm form;
    try {
    if (coefficients.empty() || initial.size() != coefficients.size())
        return form;
    const std::size_t k = coefficients.size();
    // Characteristic polynomial in ascending order:
    // x^k - c0*x^(k-1) - ... - c_{k-1}.
    Poly characteristic(k + 1, Rational(0));
    characteristic[k] = Rational(1);
    for (std::size_t i = 0; i < k; ++i)
        characteristic[k - 1 - i] = -coefficients[i];

    const auto roots = rationalRoots(characteristic);
    if (!rationalRootsComplete(roots, static_cast<int>(k))) {
        // One irreducible quadratic factor is still solvable exactly.
        if (k == 2) {
            const Rational a = characteristic[2];
            const Rational b = characteristic[1];
            const Rational c = characteristic[0];
            const Rational disc = b * b - Rational(4) * a * c;
            if (disc.isNeg()) {
                // Complex conjugate pair r e^{±iθ}: a_n = r^n (C cos nθ +
                // D sin nθ).  cos θ = α/r with α = -b/(2a), so the angle is
                // acos(-p/2 / r); acos takes one argument only.
                const Rational q = c / a;
                const Rational p = b / a;
                if (q.isZero() || q.isNeg()) return form;
                const ode::Ex r = ode::Sqrt(ode::Num(q));
                const ode::Ex cosTheta = ode::Mul(
                    ode::Num(p / Rational(-2)), ode::Pow(r, ode::Num(-1)));
                const ode::Ex theta = ode::Fn("acos", {cosTheta});
                const ode::Ex c1 = ode::Num(initial[0]);
                const ode::Ex c2 = ode::simplify(ode::Mul(
                    ode::Add(ode::Mul(ode::Num(initial[1]),
                                      ode::Pow(r, ode::Num(-1))),
                             ode::Mul(ode::Num(-1), ode::Mul(c1, ode::Fn("cos", {theta})))),
                    ode::Pow(ode::Fn("sin", {theta}), ode::Num(-1))));
                const ode::Ex nSym = ode::Sym("n");
                ode::Ex body = ode::Add(
                    ode::Mul(c1, ode::Fn("cos", {ode::Mul(nSym, theta)})),
                    ode::Mul(c2, ode::Fn("sin", {ode::Mul(nSym, theta)})));
                form.expression =
                    ode::simplify(ode::Mul(ode::Pow(r, nSym), body));
                form.ok = form.expression != nullptr;
                if (form.ok) {
                    form.plain = ode::toPlain(form.expression);
                    form.latex = ode::toLatex(form.expression);
                    form.note = "complex_conjugate_roots";
                }
                return form;
            }
            const auto quad = ode::solveQuadraticExact(a, b, c);
            if (quad.size() == 2) {
                const ode::Ex r1 = quad[0], r2 = quad[1];
                const ode::Ex a0 = ode::Num(initial[0]);
                const ode::Ex a1 = ode::Num(initial[1]);
                const ode::Ex den = ode::Add(r1, ode::Mul(ode::Num(-1), r2));
                const ode::Ex c1 = ode::simplify(ode::Mul(
                    ode::Add(a1, ode::Mul(ode::Num(-1), ode::Mul(a0, r2))), ode::Pow(den, ode::Num(-1))));
                const ode::Ex c2 = ode::simplify(ode::Mul(
                    ode::Add(ode::Mul(a0, r1), ode::Mul(ode::Num(-1), a1)), ode::Pow(den, ode::Num(-1))));
                const ode::Ex nSym = ode::Sym("n");
                form.expression = ode::simplify(ode::Add(
                    ode::Mul(c1, ode::Pow(r1, nSym)),
                    ode::Mul(c2, ode::Pow(r2, nSym))));
                form.ok = form.expression != nullptr;
                if (form.ok) {
                    form.plain = ode::toPlain(form.expression);
                    form.latex = ode::toLatex(form.expression);
                    form.note = "quadratic_roots";
                }
                return form;
            }
        }
        return form;
    }

    // Refuse a zero root: 0^n needs a piecewise Kronecker convention.
    for (const auto& root : roots)
        if (root.value.isZero()) return form;

    // Build the basis n^t r^n for every root and multiplicity, evaluate it at
    // n = 0..k-1 and solve the Vandermonde system exactly.
    struct Basis { Rational root; int power; };
    std::vector<Basis> basis;
    for (const auto& root : roots)
        for (int t = 0; t < root.multiplicity; ++t)
            basis.push_back({root.value, t});
    if (basis.size() != k) return form;

    Matrix system(k, std::vector<Rational>(k, Rational(0)));
    std::vector<Rational> rhs(k, Rational(0));
    for (std::size_t n = 0; n < k; ++n) {
        for (std::size_t j = 0; j < k; ++j) {
            Rational value(1);
            for (int t = 0; t < basis[j].power; ++t) value = value * Rational(static_cast<long long>(n));
            Rational power(1);
            for (std::size_t e = 0; e < n; ++e) power = power * basis[j].root;
            system[n][j] = value * power;
        }
        rhs[n] = initial[n];
    }
    std::vector<Rational> constants;
    if (!solveRationalSystem(std::move(system), std::move(rhs), &constants))
        return form;

    const ode::Ex nSym = ode::Sym("n");
    std::vector<ode::Ex> terms;
    for (std::size_t j = 0; j < k; ++j) {
        if (constants[j].isZero()) continue;
        ode::Ex term = ode::Num(constants[j]);
        if (basis[j].power > 0)
            term = ode::Mul(term, powN(nSym, basis[j].power));
        if (!basis[j].root.isOne())
            term = ode::Mul(term, ode::Pow(ode::Num(basis[j].root), nSym));
        terms.push_back(term);
    }
    form.expression = terms.empty() ? ode::Num(0) : ode::simplify(ode::Add(terms));
    if (!form.expression) return form;
    form.ok = true;
    form.plain = ode::toPlain(form.expression);
    form.latex = ode::toLatex(form.expression);
    form.note = "rational_roots";
    return form;
    } catch (const std::exception&) {
        // A characteristic value outside int64 has no exact closed form here.
        return ClosedForm{};
    }
}

std::vector<long long> berlekampMassey(const std::vector<long long>& sequence,
                                       long long modulus) {
    if (sequence.empty() || modulus <= 1) return {};
    std::vector<long long> C{1}, B{1};
    long long L = 0, m = 1, b = 1;
    for (std::size_t n = 0; n < sequence.size(); ++n) {
        long long d = sequence[n] % modulus;
        if (d < 0) d += modulus;
        for (long long i = 1; i <= L; ++i) {
            const long long ci = C[static_cast<std::size_t>(i)];
            const long long sn = sequence[n - static_cast<std::size_t>(i)] % modulus;
            const unsigned long long product = mulModUnsigned(
                static_cast<unsigned long long>(ci % modulus),
                static_cast<unsigned long long>((sn + modulus) % modulus),
                static_cast<unsigned long long>(modulus));
            // d and product are both below the modulus; their sum can exceed
            // LLONG_MAX for a large prime, so accumulate in unsigned space.
            d = static_cast<long long>(
                (static_cast<unsigned long long>(d) + product) %
                static_cast<unsigned long long>(modulus));
        }
        if (d == 0) {
            ++m;
            continue;
        }
        const std::vector<long long> T = C;
        long long inverse = 0;
        if (!modInverse(b, modulus, &inverse)) return {};
        const long long coef = static_cast<long long>(mulModUnsigned(
            static_cast<unsigned long long>(d),
            static_cast<unsigned long long>(inverse),
            static_cast<unsigned long long>(modulus)));
        C.resize(std::max(C.size(), B.size() + static_cast<std::size_t>(m)), 0);
        for (std::size_t j = 0; j < B.size(); ++j) {
            const long long sub = static_cast<long long>(mulModUnsigned(
                static_cast<unsigned long long>(coef),
                static_cast<unsigned long long>((B[j] % modulus + modulus) % modulus),
                static_cast<unsigned long long>(modulus)));
            long long value = C[j + static_cast<std::size_t>(m)] - sub;
            value %= modulus;
            if (value < 0) value += modulus;
            C[j + static_cast<std::size_t>(m)] = value;
        }
        if (2 * L <= static_cast<long long>(n)) {
            L = static_cast<long long>(n) + 1 - L;
            B = T;
            b = d;
            m = 1;
        } else {
            ++m;
        }
    }
    std::vector<long long> result(static_cast<std::size_t>(L));
    for (long long i = 1; i <= L; ++i) {
        long long value = -C[static_cast<std::size_t>(i)] % modulus;
        if (value < 0) value += modulus;
        result[static_cast<std::size_t>(i - 1)] = value;
    }
    return result;
}

std::vector<Rational> berlekampMasseyRational(
    const std::vector<Rational>& sequence) {
    if (sequence.empty()) return {};
    std::vector<Rational> C{Rational(1)}, B{Rational(1)};
    long long L = 0, m = 1;
    Rational b(1);
    for (std::size_t n = 0; n < sequence.size(); ++n) {
        Rational d = sequence[n];
        for (long long i = 1; i <= L; ++i)
            d = d + C[static_cast<std::size_t>(i)] *
                        sequence[n - static_cast<std::size_t>(i)];
        if (d.isZero()) {
            ++m;
            continue;
        }
        const std::vector<Rational> T = C;
        const Rational coef = d / b;
        C.resize(std::max(C.size(), B.size() + static_cast<std::size_t>(m)),
                 Rational(0));
        for (std::size_t j = 0; j < B.size(); ++j)
            C[j + static_cast<std::size_t>(m)] =
                C[j + static_cast<std::size_t>(m)] - coef * B[j];
        if (2 * L <= static_cast<long long>(n)) {
            L = static_cast<long long>(n) + 1 - L;
            B = T;
            b = d;
            m = 1;
        } else {
            ++m;
        }
    }
    std::vector<Rational> result(static_cast<std::size_t>(L));
    for (long long i = 1; i <= L; ++i)
        result[static_cast<std::size_t>(i - 1)] = -C[static_cast<std::size_t>(i)];
    return result;
}

bool recurrenceGeneratingFunction(
    const std::vector<Rational>& coefficients,
    const std::vector<Rational>& initial, std::vector<Rational>* p,
    std::vector<Rational>* q) {
    if (!p || !q || coefficients.empty() ||
        initial.size() != coefficients.size())
        return false;
    const std::size_t k = coefficients.size();
    q->assign(k + 1, Rational(0));
    (*q)[0] = Rational(1);
    for (std::size_t i = 0; i < k; ++i) (*q)[i + 1] = -coefficients[i];
    p->assign(k, Rational(0));
    for (std::size_t i = 0; i < k; ++i) {
        Rational value = initial[i];
        for (std::size_t j = 1; j <= i; ++j)
            value = value - coefficients[j - 1] * initial[i - j];
        (*p)[i] = value;
    }
    while (p->size() > 1 && p->back().isZero()) p->pop_back();
    return true;
}

// ---------------------------------------------------------------- logic

namespace {

struct BoolParser {
    const std::string& text;
    std::size_t pos{0};
    std::vector<std::string>* variables{nullptr};
    std::string* error{nullptr};

    void skip() {
        while (pos < text.size() &&
               std::isspace(static_cast<unsigned char>(text[pos])))
            ++pos;
    }

    bool consume(const std::string& token) {
        skip();
        if (text.compare(pos, token.size(), token) != 0) return false;
        pos += token.size();
        return true;
    }

    void fail(const std::string& message) {
        if (error && error->empty()) *error = message;
    }

    int variableIndex(const std::string& name) {
        for (std::size_t i = 0; i < variables->size(); ++i)
            if ((*variables)[i] == name) return static_cast<int>(i);
        variables->push_back(name);
        return static_cast<int>(variables->size() - 1);
    }

    BoolExprPtr make(BoolKind kind, std::vector<BoolExprPtr> args = {}) {
        auto node = std::make_shared<BoolExpr>();
        node->kind = kind;
        node->args = std::move(args);
        return node;
    }

    BoolExprPtr parse() {
        BoolExprPtr result = parseIff();
        skip();
        if (pos != text.size()) fail("unexpected token");
        return result;
    }

    BoolExprPtr parseIff() {
        BoolExprPtr left = parseImplies();
        while (true) {
            skip();
            if (!consume("<->")) break;
            left = make(BoolKind::Iff, {left, parseImplies()});
        }
        return left;
    }

    BoolExprPtr parseImplies() {
        BoolExprPtr left = parseOr();
        skip();
        if (consume("->")) return make(BoolKind::Implies, {left, parseImplies()});
        return left;
    }

    BoolExprPtr parseOr() {
        BoolExprPtr left = parseXor();
        while (true) {
            skip();
            if (consume("||")) {
                left = make(BoolKind::Or, {left, parseXor()});
            } else if (pos < text.size() && text[pos] == '|' &&
                       !(pos + 1 < text.size() && text[pos + 1] == '|')) {
                ++pos;
                left = make(BoolKind::Or, {left, parseXor()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseXor() {
        BoolExprPtr left = parseAnd();
        while (true) {
            skip();
            if (consume("^")) {
                left = make(BoolKind::Xor, {left, parseAnd()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseAnd() {
        BoolExprPtr left = parseNot();
        while (true) {
            skip();
            if (consume("&&")) {
                left = make(BoolKind::And, {left, parseNot()});
            } else if (pos < text.size() && text[pos] == '&' &&
                       !(pos + 1 < text.size() && text[pos + 1] == '&')) {
                ++pos;
                left = make(BoolKind::And, {left, parseNot()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseNot() {
        skip();
        if (pos < text.size() && (text[pos] == '!' || text[pos] == '~')) {
            ++pos;
            return make(BoolKind::Not, {parseNot()});
        }
        return parsePrimary();
    }

    BoolExprPtr parsePrimary() {
        skip();
        if (pos >= text.size()) {
            fail("unexpected end of formula");
            return nullptr;
        }
        if (text[pos] == '(') {
            ++pos;
            BoolExprPtr inner = parseIff();
            skip();
            if (pos >= text.size() || text[pos] != ')') {
                fail("missing closing parenthesis");
                return nullptr;
            }
            ++pos;
            return inner;
        }
        if (std::isdigit(static_cast<unsigned char>(text[pos]))) {
            const char c = text[pos++];
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = c != '0';
            return node;
        }
        if (!(std::isalpha(static_cast<unsigned char>(text[pos])) ||
              text[pos] == '_')) {
            fail("expected a variable");
            return nullptr;
        }
        const std::size_t start = pos;
        while (pos < text.size() &&
               (std::isalnum(static_cast<unsigned char>(text[pos])) ||
                text[pos] == '_'))
            ++pos;
        const std::string name = text.substr(start, pos - start);
        if (name == "true" || name == "True" || name == "T") {
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = true;
            return node;
        }
        if (name == "false" || name == "False" || name == "F") {
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = false;
            return node;
        }
        auto node = std::make_shared<BoolExpr>();
        node->kind = BoolKind::Var;
        node->var = variableIndex(name);
        return node;
    }
};

bool evalBool(const BoolExprPtr& node, const std::vector<int>& assignment) {
    if (!node) return false;
    switch (node->kind) {
        case BoolKind::Var:
            return node->var >= 0 &&
                   node->var < static_cast<int>(assignment.size()) &&
                   assignment[static_cast<std::size_t>(node->var)] != 0;
        case BoolKind::Const:
            return node->constant;
        case BoolKind::Not:
            return !evalBool(node->args[0], assignment);
        case BoolKind::And: {
            for (const auto& arg : node->args)
                if (!evalBool(arg, assignment)) return false;
            return true;
        }
        case BoolKind::Or: {
            for (const auto& arg : node->args)
                if (evalBool(arg, assignment)) return true;
            return false;
        }
        case BoolKind::Xor: {
            bool value = false;
            for (const auto& arg : node->args) value ^= evalBool(arg, assignment);
            return value;
        }
        case BoolKind::Implies:
            return !evalBool(node->args[0], assignment) ||
                   evalBool(node->args[1], assignment);
        case BoolKind::Iff:
            return evalBool(node->args[0], assignment) ==
                   evalBool(node->args[1], assignment);
    }
    return false;
}

std::string literal(const TruthTable& table, std::size_t var, bool positive) {
    return (positive ? "" : "!") + table.variables[var];
}

} // namespace

BoolExprPtr parseBoolFormula(const std::string& text,
                             std::vector<std::string>* variables,
                             std::string* error) {
    std::vector<std::string> names;
    std::string localError;
    BoolParser parser{text, 0, &names, error ? error : &localError};
    if (variables) variables->clear();
    BoolExprPtr result = parser.parse();
    if (!parser.error->empty() || !result) {
        if (variables) variables->clear();
        return nullptr;
    }
    if (variables) *variables = names;
    return result;
}

bool truthTable(const std::string& formula, TruthTable* out,
                std::string* error) {
    if (!out) return false;
    std::vector<std::string> variables;
    std::string parseError;
    BoolExprPtr expr = parseBoolFormula(formula, &variables, &parseError);
    if (!expr) {
        if (error) *error = parseError.empty() ? "invalid formula" : parseError;
        return false;
    }
    if (variables.size() > 12) {
        if (error) *error = "truth tables are limited to 12 variables";
        return false;
    }
    out->variables = variables;
    out->assignments.clear();
    out->outputs.clear();
    const std::size_t rows = std::size_t(1) << variables.size();
    for (std::size_t row = 0; row < rows; ++row) {
        std::vector<int> assignment(variables.size(), 0);
        for (std::size_t bit = 0; bit < variables.size(); ++bit)
            assignment[bit] = int((row >> (variables.size() - 1 - bit)) & 1);
        out->assignments.push_back(assignment);
        out->outputs.push_back(evalBool(expr, assignment) ? 1 : 0);
    }
    out->tautology = true;
    out->contradiction = true;
    out->satisfiable = false;
    for (int value : out->outputs) {
        if (value) {
            out->contradiction = false;
            out->satisfiable = true;
        } else {
            out->tautology = false;
        }
    }
    return true;
}

std::string canonicalDnf(const TruthTable& table) {
    std::vector<std::string> terms;
    for (std::size_t row = 0; row < table.outputs.size(); ++row) {
        if (!table.outputs[row]) continue;
        if (table.variables.empty()) return "1";
        std::vector<std::string> literals;
        for (std::size_t v = 0; v < table.variables.size(); ++v)
            literals.push_back(
                literal(table, v, table.assignments[row][v] != 0));
        std::string term;
        for (std::size_t i = 0; i < literals.size(); ++i) {
            if (i) term += " & ";
            term += literals[i];
        }
        terms.push_back(term);
    }
    if (terms.empty()) return "0";
    std::string out;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        if (i) out += " | ";
        out += terms[i];
    }
    return out;
}

std::string canonicalCnf(const TruthTable& table) {
    std::vector<std::string> clauses;
    for (std::size_t row = 0; row < table.outputs.size(); ++row) {
        if (table.outputs[row]) continue;
        if (table.variables.empty()) return "0";
        std::vector<std::string> literals;
        for (std::size_t v = 0; v < table.variables.size(); ++v)
            literals.push_back(
                literal(table, v, table.assignments[row][v] == 0));
        std::string clause = "(";
        for (std::size_t i = 0; i < literals.size(); ++i) {
            if (i) clause += " | ";
            clause += literals[i];
        }
        clause += ")";
        clauses.push_back(clause);
    }
    if (clauses.empty()) return "1";
    std::string out;
    for (std::size_t i = 0; i < clauses.size(); ++i) {
        if (i) out += " & ";
        out += clauses[i];
    }
    return out;
}

std::string minimalSop(const TruthTable& table) {
    const std::size_t n = table.variables.size();
    if (n > 6) return {};
    std::vector<int> minterms;
    for (std::size_t row = 0; row < table.outputs.size(); ++row)
        if (table.outputs[row]) {
            int term = 0;
            for (std::size_t v = 0; v < n; ++v)
                if (table.assignments[row][v])
                    term |= 1 << (n - 1 - v);
            minterms.push_back(term);
        }
    if (minterms.empty()) return "0";
    if (minterms.size() == (std::size_t(1) << n)) return "1";

    struct Term { int value; int dash; bool operator<(const Term& o) const {
        return value != o.value ? value < o.value : dash < o.dash;
    } };
    std::vector<Term> current;
    for (int m : minterms) current.push_back({m, 0});
    std::sort(current.begin(), current.end());
    current.erase(std::unique(current.begin(), current.end(),
                              [](const Term& a, const Term& b) {
                                  return a.value == b.value && a.dash == b.dash;
                              }),
                  current.end());
    std::vector<Term> primes;
    while (!current.empty()) {
        std::vector<Term> next;
        std::vector<char> used(current.size(), 0);
        for (std::size_t i = 0; i < current.size(); ++i) {
            for (std::size_t j = i + 1; j < current.size(); ++j) {
                if (current[i].dash != current[j].dash) continue;
                const int diff = current[i].value ^ current[j].value;
                if (popcount32(static_cast<unsigned>(diff)) != 1) continue;
                if ((diff & ~current[i].dash) != diff) continue;
                used[i] = used[j] = 1;
                next.push_back({current[i].value & ~diff,
                                current[i].dash | diff});
            }
        }
        for (std::size_t i = 0; i < current.size(); ++i)
            if (!used[i]) primes.push_back(current[i]);
        std::sort(next.begin(), next.end());
        next.erase(std::unique(next.begin(), next.end(),
                               [](const Term& a, const Term& b) {
                                   return a.value == b.value && a.dash == b.dash;
                               }),
                   next.end());
        current.swap(next);
    }
    // Deduplicate primes.
    std::sort(primes.begin(), primes.end());
    primes.erase(std::unique(primes.begin(), primes.end(),
                             [](const Term& a, const Term& b) {
                                 return a.value == b.value && a.dash == b.dash;
                             }),
                 primes.end());

    const std::size_t count = minterms.size();
    std::vector<unsigned long long> cover(primes.size(), 0);
    for (std::size_t p = 0; p < primes.size(); ++p) {
        for (std::size_t i = 0; i < count; ++i) {
            const int diff = primes[p].value ^ minterms[i];
            if ((diff & ~primes[p].dash) == 0)
                cover[p] |= 1ULL << i;
        }
    }
    const unsigned long long all = (count == 64) ? ~0ULL : ((1ULL << count) - 1);

    std::vector<int> best;
    std::vector<int> chosen;
    std::size_t bestLiterals = std::numeric_limits<std::size_t>::max();
    std::size_t nodes = 0;

    std::function<void(unsigned long long, std::size_t)> search =
        [&](unsigned long long covered, std::size_t literals) {
            if (++nodes > 500000) return;
            if (covered == all) {
                if (best.empty() || chosen.size() < best.size() ||
                    (chosen.size() == best.size() && literals < bestLiterals)) {
                    best = chosen;
                    bestLiterals = literals;
                }
                return;
            }
            // A cover with more terms than the incumbent cannot win, and an
            // equal-term cover can only win with fewer literals.
            if (!best.empty() &&
                (chosen.size() > best.size() ||
                 (chosen.size() == best.size() && literals >= bestLiterals)))
                return;
            int uncovered = -1;
            int bestCount = 1 << 30;
            for (std::size_t i = 0; i < count; ++i) {
                if (covered & (1ULL << i)) continue;
                int candidates = 0;
                for (std::size_t p = 0; p < primes.size(); ++p)
                    if (cover[p] & (1ULL << i)) ++candidates;
                if (candidates < bestCount) {
                    bestCount = candidates;
                    uncovered = static_cast<int>(i);
                }
            }
            if (uncovered < 0) return;
            for (std::size_t p = 0; p < primes.size(); ++p) {
                if (!(cover[p] & (1ULL << static_cast<std::size_t>(uncovered))))
                    continue;
                chosen.push_back(static_cast<int>(p));
                search(covered | cover[p],
                       literals + static_cast<std::size_t>(
                                      popcount32(static_cast<unsigned>(
                                          (~primes[p].dash) & ((1 << n) - 1)))));
                chosen.pop_back();
            }
        };
    search(0, 0);
    if (best.empty()) return canonicalDnf(table);

    std::vector<std::string> terms;
    for (int index : best) {
        const Term& term = primes[static_cast<std::size_t>(index)];
        const int fixed = (~term.dash) & ((1 << n) - 1);
        if (fixed == 0) return "1";
        std::string text;
        for (std::size_t v = 0; v < n; ++v) {
            const int bit = 1 << (n - 1 - v);
            if (!(fixed & bit)) continue;
            if (!text.empty()) text += " & ";
            text += literal(table, v, (term.value & bit) != 0);
        }
        terms.push_back(text);
    }
    std::string out;
    for (std::size_t i = 0; i < terms.size(); ++i) {
        if (i) out += " | ";
        out += terms[i];
    }
    return out;
}

// ---------------------------------------------------------------- relations

bool analyzeRelation(const std::vector<std::vector<int>>& matrix,
                     RelationAnalysis* out) {
    if (!out) return false;
    const std::size_t n = matrix.size();
    if (n > kMaxRelationSize) return false;
    for (const auto& row : matrix)
        if (row.size() != n) return false;
    for (const auto& row : matrix)
        for (int value : row)
            if (value != 0 && value != 1) return false;
    out->n = static_cast<int>(n);
    out->reflexive = true;
    out->irreflexive = true;
    out->symmetric = true;
    out->antisymmetric = true;
    out->transitive = true;
    for (std::size_t i = 0; i < n; ++i) {
        if (!matrix[i][i]) out->reflexive = false;
        if (matrix[i][i]) out->irreflexive = false;
        for (std::size_t j = 0; j < n; ++j) {
            if (matrix[i][j] != matrix[j][i]) out->symmetric = false;
            if (i != j && matrix[i][j] && matrix[j][i]) out->antisymmetric = false;
            for (std::size_t k = 0; k < n; ++k)
                if (matrix[i][j] && matrix[j][k] && !matrix[i][k])
                    out->transitive = false;
        }
    }
    out->equivalence = out->reflexive && out->symmetric && out->transitive;
    out->partialOrder = out->reflexive && out->antisymmetric && out->transitive;
    out->totalOrder = out->partialOrder;
    if (out->totalOrder) {
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < n; ++j)
                if (!matrix[i][j] && !matrix[j][i]) out->totalOrder = false;
    }

    out->transitiveClosure = matrix;
    for (std::size_t k = 0; k < n; ++k)
        for (std::size_t i = 0; i < n; ++i)
            if (out->transitiveClosure[i][k])
                for (std::size_t j = 0; j < n; ++j)
                    if (out->transitiveClosure[k][j])
                        out->transitiveClosure[i][j] = 1;

    out->equivalenceClasses.clear();
    if (out->equivalence) {
        std::vector<int> parent(n);
        std::iota(parent.begin(), parent.end(), 0);
        std::function<int(int)> find = [&](int x) {
            while (parent[static_cast<std::size_t>(x)] != x) {
                parent[static_cast<std::size_t>(x)] =
                    parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
                x = parent[static_cast<std::size_t>(x)];
            }
            return x;
        };
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = i + 1; j < n; ++j)
                if (matrix[i][j]) {
                    const int a = find(static_cast<int>(i));
                    const int b = find(static_cast<int>(j));
                    if (a != b) parent[static_cast<std::size_t>(b)] = a;
                }
        std::map<int, std::vector<int>> groups;
        for (std::size_t i = 0; i < n; ++i)
            groups[find(static_cast<int>(i))].push_back(static_cast<int>(i));
        for (const auto& [root, members] : groups) {
            (void)root;
            out->equivalenceClasses.push_back(members);
        }
    }

    out->hasseEdges.clear();
    out->minimal.clear();
    out->maximal.clear();
    out->least.clear();
    out->greatest.clear();
    out->lattice = false;
    if (out->partialOrder) {
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                if (i == j || !matrix[i][j]) continue;
                bool cover = true;
                for (std::size_t k = 0; k < n; ++k) {
                    if (k == i || k == j) continue;
                    if (matrix[i][k] && matrix[k][j]) {
                        cover = false;
                        break;
                    }
                }
                if (cover) out->hasseEdges.push_back(
                    {static_cast<int>(i), static_cast<int>(j)});
            }
        }
        for (std::size_t i = 0; i < n; ++i) {
            bool minimal = true, maximal = true;
            for (std::size_t j = 0; j < n; ++j) {
                if (i == j) continue;
                if (matrix[j][i]) minimal = false;
                if (matrix[i][j]) maximal = false;
            }
            if (minimal) out->minimal.push_back(static_cast<int>(i));
            if (maximal) out->maximal.push_back(static_cast<int>(i));
        }
        for (std::size_t i = 0; i < n; ++i) {
            bool least = true;
            for (std::size_t j = 0; j < n; ++j)
                if (!matrix[i][j]) least = false;
            if (least) out->least.push_back(static_cast<int>(i));
            bool greatest = true;
            for (std::size_t j = 0; j < n; ++j)
                if (!matrix[j][i]) greatest = false;
            if (greatest) out->greatest.push_back(static_cast<int>(i));
        }
        out->lattice = true;
        for (std::size_t a = 0; a < n && out->lattice; ++a) {
            for (std::size_t b = 0; b < n && out->lattice; ++b) {
                std::vector<int> upper, lower;
                for (std::size_t x = 0; x < n; ++x) {
                    if (matrix[a][x] && matrix[b][x]) upper.push_back(static_cast<int>(x));
                    if (matrix[x][a] && matrix[x][b]) lower.push_back(static_cast<int>(x));
                }
                auto uniqueBound = [&](const std::vector<int>& set, bool upperBound) {
                    std::vector<int> candidates;
                    for (int x : set) {
                        bool bound = true;
                        for (int y : set) {
                            if (x == y) continue;
                            const bool le = upperBound ? matrix[x][y] : matrix[y][x];
                            if (!le) { bound = false; break; }
                        }
                        if (bound) candidates.push_back(x);
                    }
                    return candidates.size() == 1;
                };
                if (!uniqueBound(upper, true) || !uniqueBound(lower, false))
                    out->lattice = false;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------- graphs

namespace {

struct Dsu {
    std::vector<int> parent, rank;
    explicit Dsu(int n) : parent(static_cast<std::size_t>(n)), rank(static_cast<std::size_t>(n), 0) {
        std::iota(parent.begin(), parent.end(), 0);
    }
    int find(int x) {
        while (parent[static_cast<std::size_t>(x)] != x) {
            parent[static_cast<std::size_t>(x)] =
                parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
            x = parent[static_cast<std::size_t>(x)];
        }
        return x;
    }
    bool unite(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) return false;
        if (rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)])
            std::swap(a, b);
        parent[static_cast<std::size_t>(b)] = a;
        if (rank[static_cast<std::size_t>(a)] == rank[static_cast<std::size_t>(b)])
            ++rank[static_cast<std::size_t>(a)];
        return true;
    }
};

struct Tarjan {
    int n;
    const std::vector<std::vector<int>>& adjacency;
    std::vector<int> index, low, stack;
    std::vector<char> onStack;
    int counter{0};
    std::vector<std::vector<int>> components;

    Tarjan(int n_, const std::vector<std::vector<int>>& adj)
        : n(n_), adjacency(adj), index(static_cast<std::size_t>(n_), -1),
          low(static_cast<std::size_t>(n_), 0),
          onStack(static_cast<std::size_t>(n_), 0) {}

    void dfs(int v) {
        index[static_cast<std::size_t>(v)] = low[static_cast<std::size_t>(v)] = counter++;
        stack.push_back(v);
        onStack[static_cast<std::size_t>(v)] = 1;
        for (int w : adjacency[static_cast<std::size_t>(v)]) {
            if (index[static_cast<std::size_t>(w)] < 0) {
                dfs(w);
                low[static_cast<std::size_t>(v)] =
                    std::min(low[static_cast<std::size_t>(v)],
                             low[static_cast<std::size_t>(w)]);
            } else if (onStack[static_cast<std::size_t>(w)]) {
                low[static_cast<std::size_t>(v)] =
                    std::min(low[static_cast<std::size_t>(v)],
                             index[static_cast<std::size_t>(w)]);
            }
        }
        if (low[static_cast<std::size_t>(v)] == index[static_cast<std::size_t>(v)]) {
            std::vector<int> component;
            while (true) {
                const int w = stack.back();
                stack.pop_back();
                onStack[static_cast<std::size_t>(w)] = 0;
                component.push_back(w);
                if (w == v) break;
            }
            std::sort(component.begin(), component.end());
            components.push_back(std::move(component));
        }
    }

    void run() {
        for (int v = 0; v < n; ++v)
            if (index[static_cast<std::size_t>(v)] < 0) dfs(v);
    }
};

void bridgeDfs(int v, int parentEdge, int n,
               const std::vector<std::vector<std::pair<int, int>>>& adjacency,
               std::vector<int>& disc, std::vector<int>& low, int& timer,
               std::vector<std::pair<int, int>>& result) {
    disc[static_cast<std::size_t>(v)] = low[static_cast<std::size_t>(v)] = timer++;
    for (const auto& [to, id] : adjacency[static_cast<std::size_t>(v)]) {
        if (id == parentEdge) continue;
        if (disc[static_cast<std::size_t>(to)] < 0) {
            bridgeDfs(to, id, n, adjacency, disc, low, timer, result);
            low[static_cast<std::size_t>(v)] =
                std::min(low[static_cast<std::size_t>(v)],
                         low[static_cast<std::size_t>(to)]);
            if (low[static_cast<std::size_t>(to)] >
                disc[static_cast<std::size_t>(v)])
                result.push_back({std::min(v, to), std::max(v, to)});
        } else {
            low[static_cast<std::size_t>(v)] =
                std::min(low[static_cast<std::size_t>(v)],
                         disc[static_cast<std::size_t>(to)]);
        }
    }
}

bool bareissDeterminant(std::vector<std::vector<long long>> matrix,
                        long long* determinant) {
    if (!determinant) return false;
    const std::size_t n = matrix.size();
    if (n == 0) {
        *determinant = 1;
        return true;
    }
    long long previous = 1;
    int sign = 1;
    for (std::size_t k = 0; k < n; ++k) {
        std::size_t pivot = k;
        while (pivot < n && matrix[pivot][k] == 0) ++pivot;
        if (pivot == n) {
            *determinant = 0;
            return true;
        }
        if (pivot != k) {
            std::swap(matrix[pivot], matrix[k]);
            sign = -sign;
        }
        const long long pivotValue = matrix[k][k];
        for (std::size_t i = k + 1; i < n; ++i) {
            for (std::size_t j = k + 1; j < n; ++j) {
                long long first = 0, second = 0, numerator = 0;
                if (mulOverflows(matrix[i][j], pivotValue, &first) ||
                    mulOverflows(matrix[i][k], matrix[k][j], &second) ||
                    subOverflows(first, second, &numerator))
                    return false;
                if (previous == 0 || numerator % previous != 0) return false;
                matrix[i][j] = numerator / previous;
            }
            matrix[i][k] = 0;
        }
        previous = pivotValue;
    }
    if (mulOverflows(static_cast<long long>(sign), matrix[n - 1][n - 1],
                     determinant))
        return false;
    return true;
}

} // namespace

bool dijkstra(int n, const std::vector<WeightedEdge>& edges, int source,
              std::vector<long long>* distance, std::vector<int>* parent) {
    if (!distance || !parent || !graphSizeFits(n) || source < 0 || source >= n)
        return false;
    struct Item { long long dist; int node; };
    struct Greater { bool operator()(const Item& a, const Item& b) const {
        return a.dist > b.dist;
    } };
    std::vector<std::vector<std::pair<int, long long>>> adjacency(
        static_cast<std::size_t>(n));
    for (const auto& e : edges) {
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n || e.weight < 0)
            return false;
        adjacency[static_cast<std::size_t>(e.from)].push_back({e.to, e.weight});
    }
    distance->assign(static_cast<std::size_t>(n),
                     std::numeric_limits<long long>::max());
    parent->assign(static_cast<std::size_t>(n), -1);
    (*distance)[static_cast<std::size_t>(source)] = 0;
    std::priority_queue<Item, std::vector<Item>, Greater> queue;
    queue.push({0, source});
    while (!queue.empty()) {
        const auto [d, v] = queue.top();
        queue.pop();
        if (d != (*distance)[static_cast<std::size_t>(v)]) continue;
        for (const auto& [to, weight] : adjacency[static_cast<std::size_t>(v)]) {
            long long next = 0;
            if (addOverflows(d, weight, &next)) continue;
            if (next >= (*distance)[static_cast<std::size_t>(to)]) continue;
            (*distance)[static_cast<std::size_t>(to)] = next;
            (*parent)[static_cast<std::size_t>(to)] = v;
            queue.push({next, to});
        }
    }
    return true;
}

bool bellmanFord(int n, const std::vector<WeightedEdge>& edges, int source,
                 std::vector<long long>* distance, std::vector<int>* parent,
                 bool* negative_cycle) {
    if (!distance || !parent || !negative_cycle || !graphSizeFits(n) ||
        source < 0 || source >= n)
        return false;
    distance->assign(static_cast<std::size_t>(n),
                     std::numeric_limits<long long>::max());
    parent->assign(static_cast<std::size_t>(n), -1);
    (*distance)[static_cast<std::size_t>(source)] = 0;
    *negative_cycle = false;
    for (int round = 0; round < n - 1; ++round) {
        bool changed = false;
        for (const auto& e : edges) {
            if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) return false;
            const long long base = (*distance)[static_cast<std::size_t>(e.from)];
            if (base == std::numeric_limits<long long>::max()) continue;
            long long next = 0;
            if (addOverflows(base, e.weight, &next)) continue;
            if (next < (*distance)[static_cast<std::size_t>(e.to)]) {
                (*distance)[static_cast<std::size_t>(e.to)] = next;
                (*parent)[static_cast<std::size_t>(e.to)] = e.from;
                changed = true;
            }
        }
        if (!changed) break;
    }
    for (const auto& e : edges) {
        const long long base = (*distance)[static_cast<std::size_t>(e.from)];
        if (base == std::numeric_limits<long long>::max()) continue;
        long long next = 0;
        if (addOverflows(base, e.weight, &next)) continue;
        if (next < (*distance)[static_cast<std::size_t>(e.to)]) {
            *negative_cycle = true;
            break;
        }
    }
    return true;
}

bool kruskal(int n, const std::vector<WeightedEdge>& edges,
             std::vector<WeightedEdge>* mst, long long* total_weight) {
    if (!mst || !total_weight || !graphSizeFits(n)) return false;
    for (const auto& e : edges)
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n) return false;
    std::vector<WeightedEdge> sorted = edges;
    std::sort(sorted.begin(), sorted.end(), [](const WeightedEdge& a,
                                               const WeightedEdge& b) {
        if (a.weight != b.weight) return a.weight < b.weight;
        if (a.from != b.from) return a.from < b.from;
        return a.to < b.to;
    });
    Dsu dsu(n);
    mst->clear();
    long long total = 0;
    for (const auto& e : sorted) {
        if (!dsu.unite(e.from, e.to)) continue;
        mst->push_back(e);
        if (addOverflows(total, e.weight, &total)) return false;
        if (static_cast<int>(mst->size()) == n - 1) break;
    }
    *total_weight = total;
    return static_cast<int>(mst->size()) == n - 1;
}

bool edmondsKarp(int n, std::vector<FlowEdge>* edges, int source, int sink,
                 long long* max_flow) {
    if (!edges || !max_flow || !graphSizeFits(n) || source < 0 ||
        source >= n || sink < 0 || sink >= n || source == sink)
        return false;
    for (const auto& e : *edges)
        if (e.from < 0 || e.from >= n || e.to < 0 || e.to >= n ||
            e.capacity < 0)
            return false;

    // One residual arc per original edge (plus a reverse arc) keeps parallel
    // edges apart.  A shared capacity matrix merged them, so the per-edge flow
    // report could add up to more than the total flow.
    struct Arc {
        int to;
        long long residual;
        int reverse;
    };
    const std::size_t none = std::numeric_limits<std::size_t>::max();
    std::vector<std::vector<Arc>> graph(static_cast<std::size_t>(n));
    std::vector<std::size_t> forward(edges->size(), none);
    for (std::size_t i = 0; i < edges->size(); ++i) {
        const FlowEdge& e = (*edges)[i];
        if (e.from == e.to) continue; // a self-loop carries no s-t flow
        const std::size_t from = static_cast<std::size_t>(e.from);
        const std::size_t to = static_cast<std::size_t>(e.to);
        forward[i] = graph[from].size();
        const int back = static_cast<int>(graph[to].size());
        graph[from].push_back({e.to, e.capacity, back});
        graph[to].push_back({e.from, 0, static_cast<int>(forward[i])});
    }

    long long flow = 0;
    std::vector<int> parentVertex(static_cast<std::size_t>(n));
    std::vector<int> parentArc(static_cast<std::size_t>(n));
    while (true) {
        std::fill(parentVertex.begin(), parentVertex.end(), -1);
        parentVertex[static_cast<std::size_t>(source)] = source;
        std::queue<int> queue;
        queue.push(source);
        while (!queue.empty() &&
               parentVertex[static_cast<std::size_t>(sink)] < 0) {
            const int v = queue.front();
            queue.pop();
            const auto& arcs = graph[static_cast<std::size_t>(v)];
            for (std::size_t a = 0; a < arcs.size(); ++a) {
                const Arc& arc = arcs[a];
                if (arc.residual <= 0 ||
                    parentVertex[static_cast<std::size_t>(arc.to)] >= 0)
                    continue;
                parentVertex[static_cast<std::size_t>(arc.to)] = v;
                parentArc[static_cast<std::size_t>(arc.to)] =
                    static_cast<int>(a);
                queue.push(arc.to);
            }
        }
        if (parentVertex[static_cast<std::size_t>(sink)] < 0) break;
        long long pushed = std::numeric_limits<long long>::max();
        for (int v = sink; v != source;) {
            const int u = parentVertex[static_cast<std::size_t>(v)];
            const std::size_t arcIndex =
                static_cast<std::size_t>(parentArc[static_cast<std::size_t>(v)]);
            pushed = std::min(
                pushed,
                graph[static_cast<std::size_t>(u)][arcIndex].residual);
            v = u;
        }
        for (int v = sink; v != source;) {
            const int u = parentVertex[static_cast<std::size_t>(v)];
            Arc& arc = graph[static_cast<std::size_t>(u)]
                            [static_cast<std::size_t>(
                                parentArc[static_cast<std::size_t>(v)])];
            Arc& reverse = graph[static_cast<std::size_t>(arc.to)]
                                [static_cast<std::size_t>(arc.reverse)];
            arc.residual -= pushed;
            if (addOverflows(reverse.residual, pushed, &reverse.residual))
                return false;
            v = u;
        }
        if (addOverflows(flow, pushed, &flow)) return false;
    }
    for (std::size_t i = 0; i < edges->size(); ++i) {
        if (forward[i] == none) {
            (*edges)[i].flow = 0;
            continue;
        }
        const FlowEdge& e = (*edges)[i];
        const long long residual =
            graph[static_cast<std::size_t>(e.from)][forward[i]].residual;
        (*edges)[i].flow = e.capacity - residual;
    }
    *max_flow = flow;
    return true;
}

std::vector<std::vector<int>> stronglyConnectedComponents(
    int n, const std::vector<std::pair<int, int>>& edges) {
    if (!graphSizeFits(n)) return {};
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges)
        if (from >= 0 && from < n && to >= 0 && to < n)
            adjacency[static_cast<std::size_t>(from)].push_back(to);
    Tarjan tarjan(n, adjacency);
    tarjan.run();
    std::sort(tarjan.components.begin(), tarjan.components.end(),
              [](const std::vector<int>& a, const std::vector<int>& b) {
                  return a.empty() ? !b.empty() : (!b.empty() && a.front() < b.front());
              });
    return tarjan.components;
}

std::vector<std::pair<int, int>> bridges(
    int n, const std::vector<std::pair<int, int>>& edges) {
    if (!graphSizeFits(n)) return {};
    std::vector<std::vector<std::pair<int, int>>> adjacency(
        static_cast<std::size_t>(n));
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const auto& [from, to] = edges[i];
        if (from < 0 || from >= n || to < 0 || to >= n) continue;
        adjacency[static_cast<std::size_t>(from)].push_back(
            {to, static_cast<int>(i)});
        adjacency[static_cast<std::size_t>(to)].push_back(
            {from, static_cast<int>(i)});
    }
    std::vector<int> disc(static_cast<std::size_t>(n), -1),
        low(static_cast<std::size_t>(n), 0);
    std::vector<std::pair<int, int>> result;
    int timer = 0;
    for (int v = 0; v < n; ++v)
        if (disc[static_cast<std::size_t>(v)] < 0)
            bridgeDfs(v, -1, n, adjacency, disc, low, timer, result);
    std::sort(result.begin(), result.end());
    return result;
}

bool isConnectedUndirected(int n, const std::vector<std::pair<int, int>>& edges) {
    if (n <= 0) return true;
    if (n > kMaxGraphVertices) return false;
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        adjacency[static_cast<std::size_t>(from)].push_back(to);
        adjacency[static_cast<std::size_t>(to)].push_back(from);
    }
    std::vector<char> seen(static_cast<std::size_t>(n), 0);
    std::vector<int> stack{0};
    seen[0] = 1;
    while (!stack.empty()) {
        const int v = stack.back();
        stack.pop_back();
        for (int to : adjacency[static_cast<std::size_t>(v)])
            if (!seen[static_cast<std::size_t>(to)]) {
                seen[static_cast<std::size_t>(to)] = 1;
                stack.push_back(to);
            }
    }
    for (char value : seen)
        if (!value) return false;
    return true;
}

bool kirchhoffSpanningTrees(int n,
                            const std::vector<std::vector<long long>>& adjacency,
                            long long* trees) {
    if (!trees || n < 0 || n > kMaxGraphVertices) return false;
    if (n == 0) {
        *trees = 0;
        return true;
    }
    if (n == 1) {
        *trees = 1;
        return true;
    }
    if (static_cast<int>(adjacency.size()) != n) return false;
    // Validate every row length before any symmetry read, so a malformed row
    // cannot be indexed through its mirror.
    for (int i = 0; i < n; ++i)
        if (static_cast<int>(adjacency[static_cast<std::size_t>(i)].size()) != n)
            return false;
    // The Laplacian is built from the first n-1 rows, so a malformed final row
    // would otherwise be read only by accident (or not at all).
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            const long long weight = adjacency[static_cast<std::size_t>(i)]
                                               [static_cast<std::size_t>(j)];
            if (weight < 0) return false;
            if (weight != adjacency[static_cast<std::size_t>(j)]
                                    [static_cast<std::size_t>(i)])
                return false;
        }
    }
    const int m = n - 1;
    std::vector<std::vector<long long>> laplacian(
        static_cast<std::size_t>(m), std::vector<long long>(static_cast<std::size_t>(m), 0));
    for (int i = 0; i < m; ++i) {
        long long degree = 0;
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            const long long weight = adjacency[static_cast<std::size_t>(i)]
                                               [static_cast<std::size_t>(j)];
            if (addOverflows(degree, weight, &degree)) return false;
            if (j < m)
                laplacian[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] =
                    -weight;
        }
        laplacian[static_cast<std::size_t>(i)][static_cast<std::size_t>(i)] = degree;
    }
    return bareissDeterminant(std::move(laplacian), trees);
}

bool hasEulerianCircuit(int n, const std::vector<std::pair<int, int>>& edges,
                        bool* out) {
    if (!out || n < 0 || n > kMaxGraphVertices) return false;
    std::vector<int> degree(static_cast<std::size_t>(n), 0);
    std::vector<char> used(static_cast<std::size_t>(n), 0);
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        ++degree[static_cast<std::size_t>(from)];
        ++degree[static_cast<std::size_t>(to)];
        used[static_cast<std::size_t>(from)] = 1;
        used[static_cast<std::size_t>(to)] = 1;
    }
    bool any = false;
    int start = -1;
    for (int i = 0; i < n; ++i) {
        if (used[static_cast<std::size_t>(i)]) {
            any = true;
            if (start < 0) start = i;
        }
    }
    if (!any) {
        *out = true;
        return true;
    }
    // Isolated vertices are irrelevant to an Eulerian circuit; only the
    // vertices that actually carry edges must lie in one component.
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges) {
        adjacency[static_cast<std::size_t>(from)].push_back(to);
        adjacency[static_cast<std::size_t>(to)].push_back(from);
    }
    std::vector<char> seen(static_cast<std::size_t>(n), 0);
    std::vector<int> stack{start};
    seen[static_cast<std::size_t>(start)] = 1;
    while (!stack.empty()) {
        const int v = stack.back();
        stack.pop_back();
        for (int to : adjacency[static_cast<std::size_t>(v)])
            if (!seen[static_cast<std::size_t>(to)]) {
                seen[static_cast<std::size_t>(to)] = 1;
                stack.push_back(to);
            }
    }
    *out = true;
    for (int i = 0; i < n; ++i)
        if (used[static_cast<std::size_t>(i)] &&
            !seen[static_cast<std::size_t>(i)])
            *out = false;
    for (int d : degree)
        if (d % 2 != 0) *out = false;
    return true;
}

bool isBipartite(int n, const std::vector<std::pair<int, int>>& edges,
                 bool* out) {
    if (!out || n < 0 || n > kMaxGraphVertices) return false;
    std::vector<std::vector<int>> adjacency(static_cast<std::size_t>(n));
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        adjacency[static_cast<std::size_t>(from)].push_back(to);
        adjacency[static_cast<std::size_t>(to)].push_back(from);
    }
    std::vector<int> color(static_cast<std::size_t>(n), -1);
    for (int start = 0; start < n; ++start) {
        if (color[static_cast<std::size_t>(start)] >= 0) continue;
        color[static_cast<std::size_t>(start)] = 0;
        std::queue<int> queue;
        queue.push(start);
        while (!queue.empty()) {
            const int v = queue.front();
            queue.pop();
            for (int to : adjacency[static_cast<std::size_t>(v)]) {
                if (color[static_cast<std::size_t>(to)] < 0) {
                    color[static_cast<std::size_t>(to)] =
                        color[static_cast<std::size_t>(v)] ^ 1;
                    queue.push(to);
                } else if (color[static_cast<std::size_t>(to)] ==
                           color[static_cast<std::size_t>(v)]) {
                    *out = false;
                    return true;
                }
            }
        }
    }
    *out = true;
    return true;
}

int chromaticNumberSmall(int n, const std::vector<std::pair<int, int>>& edges,
                         int max_colors) {
    if (n < 0 || max_colors < 1 || n > 24) return -1;
    if (n == 0) return 0;
    std::vector<std::vector<char>> adjacent(
        static_cast<std::size_t>(n), std::vector<char>(static_cast<std::size_t>(n), 0));
    std::vector<int> degree(static_cast<std::size_t>(n), 0);
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return -1;
        if (from == to) return -1;
        if (adjacent[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)])
            continue;
        adjacent[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)] = 1;
        adjacent[static_cast<std::size_t>(to)][static_cast<std::size_t>(from)] = 1;
        ++degree[static_cast<std::size_t>(from)];
        ++degree[static_cast<std::size_t>(to)];
    }

    // DSATUR: colour the uncoloured vertex with the most differently coloured
    // neighbours, breaking ties by degree.  Colours are introduced in order, so
    // permutations of a colouring are never explored.  The node budget turns a
    // pathological instance into a refusal instead of a hang.
    std::vector<int> color(static_cast<std::size_t>(n), -1);
    std::vector<unsigned> saturation(static_cast<std::size_t>(n), 0);
    int maxColor = -1;
    std::size_t nodes = 0;
    bool exhausted = false;
    std::function<bool(int, int)> assign = [&](int colored, int colors) {
        if (colored == n) return true;
        if (++nodes > 2000000) {
            exhausted = true;
            return false;
        }
        int vertex = -1;
        int bestSaturation = -1;
        int bestDegree = -1;
        for (int v = 0; v < n; ++v) {
            if (color[static_cast<std::size_t>(v)] >= 0) continue;
            const int sat = popcount32(saturation[static_cast<std::size_t>(v)]);
            if (sat > bestSaturation ||
                (sat == bestSaturation &&
                 degree[static_cast<std::size_t>(v)] > bestDegree)) {
                vertex = v;
                bestSaturation = sat;
                bestDegree = degree[static_cast<std::size_t>(v)];
            }
        }
        if (vertex < 0) return true;
        const int limit = std::min(colors - 1, maxColor + 1);
        for (int c = 0; c <= limit; ++c) {
            if (saturation[static_cast<std::size_t>(vertex)] & (1u << c))
                continue;
            const int savedMax = maxColor;
            color[static_cast<std::size_t>(vertex)] = c;
            if (c > maxColor) maxColor = c;
            std::vector<int> touched;
            for (int u = 0; u < n; ++u) {
                if (color[static_cast<std::size_t>(u)] >= 0 ||
                    !adjacent[static_cast<std::size_t>(vertex)]
                             [static_cast<std::size_t>(u)])
                    continue;
                saturation[static_cast<std::size_t>(u)] |= 1u << c;
                touched.push_back(u);
            }
            if (assign(colored + 1, colors)) return true;
            color[static_cast<std::size_t>(vertex)] = -1;
            maxColor = savedMax;
            for (int u : touched) {
                unsigned mask = 0;
                for (int w = 0; w < n; ++w)
                    if (color[static_cast<std::size_t>(w)] >= 0 &&
                        adjacent[static_cast<std::size_t>(u)]
                                [static_cast<std::size_t>(w)])
                        mask |= 1u << color[static_cast<std::size_t>(w)];
                saturation[static_cast<std::size_t>(u)] = mask;
            }
            if (exhausted) return false;
        }
        return false;
    };
    for (int colors = 1; colors <= max_colors; ++colors) {
        std::fill(color.begin(), color.end(), -1);
        std::fill(saturation.begin(), saturation.end(), 0);
        maxColor = -1;
        nodes = 0;
        exhausted = false;
        if (assign(0, colors)) return colors;
        if (exhausted) return -1;
    }
    return -1;
}

bool hasHamiltonianCycle(int n, const std::vector<std::pair<int, int>>& edges,
                         bool* out) {
    if (!out || n < 0 || n > kMaxHamiltonianVertices) return false;
    // A simple cycle needs at least three vertices; K2 would otherwise count
    // the same edge twice as a cycle.
    if (n < 3) {
        *out = false;
        return true;
    }
    std::vector<std::vector<char>> adjacent(
        static_cast<std::size_t>(n), std::vector<char>(static_cast<std::size_t>(n), 0));
    for (const auto& [from, to] : edges) {
        if (from < 0 || from >= n || to < 0 || to >= n) return false;
        adjacent[static_cast<std::size_t>(from)][static_cast<std::size_t>(to)] = 1;
        adjacent[static_cast<std::size_t>(to)][static_cast<std::size_t>(from)] = 1;
    }

    // Held–Karp reachability: reachable[mask] is a bit set of the vertices at
    // which a path from 0 can end after visiting exactly `mask`.  This replaces
    // the factorial DFS that could lock the engine on a 20-vertex graph.
    const unsigned full = (1u << static_cast<unsigned>(n)) - 1u;
    std::vector<unsigned> reachable(static_cast<std::size_t>(full) + 1, 0);
    reachable[1] = 1; // the path that has visited only vertex 0
    for (unsigned mask = 1; mask <= full; ++mask) {
        unsigned ends = reachable[mask];
        while (ends != 0) {
            int v = 0;
            while ((ends & (1u << v)) == 0) ++v;
            ends &= ends - 1;
            for (int u = 0; u < n; ++u) {
                if ((mask & (1u << u)) ||
                    !adjacent[static_cast<std::size_t>(v)]
                             [static_cast<std::size_t>(u)])
                    continue;
                reachable[mask | (1u << u)] |= 1u << u;
            }
        }
    }
    const unsigned ends = reachable[full] & ~1u;
    for (int v = 1; v < n; ++v)
        if ((ends & (1u << v)) &&
            adjacent[static_cast<std::size_t>(v)][0]) {
            *out = true;
            return true;
        }
    *out = false;
    return true;
}

} // namespace discrete
} // namespace infinit
