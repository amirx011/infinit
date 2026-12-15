// Infinit Lab — exact discrete mathematics engines: recurrence_helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "discrete_mathematics/engine/internal.hpp"

namespace infinit {
namespace discrete {

using namespace detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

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

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace discrete
} // namespace infinit
