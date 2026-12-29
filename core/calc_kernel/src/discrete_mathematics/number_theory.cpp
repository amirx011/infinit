// infinit — exact arithmetic, number theory and radical denesting.
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "kernel/internal.hpp"
#include "foundation/numeric/numeric.hpp"
#include "kernel/plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>

namespace calc_kernel {
namespace {

using detail::Ex;

// --------------------------------------------------------------- int64 math
std::uint64_t mulmod(std::uint64_t a, std::uint64_t b, std::uint64_t m) {
#if defined(__SIZEOF_INT128__)
    return std::uint64_t((__uint128_t)a * b % m);
#else
    std::uint64_t r = 0;
    a %= m;
    while (b) {
        if (b & 1) r = (r + a) % m;
        a = (a + a) % m;
        b >>= 1;
    }
    return r;
#endif
}

std::uint64_t powmod(std::uint64_t a, std::uint64_t e, std::uint64_t m) {
    std::uint64_t r = 1 % m;
    a %= m;
    while (e) {
        if (e & 1) r = mulmod(r, a, m);
        a = mulmod(a, a, m);
        e >>= 1;
    }
    return r;
}

bool isPrime64(std::uint64_t n) {
    if (n < 2) return false;
    for (std::uint64_t p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL, 17ULL, 19ULL,
                            23ULL, 29ULL, 31ULL, 37ULL}) {
        if (n % p == 0) return n == p;
    }
    std::uint64_t d = n - 1;
    int s = 0;
    while ((d & 1) == 0) { d >>= 1; ++s; }
    for (std::uint64_t a : {2ULL, 325ULL, 9375ULL, 28178ULL, 450775ULL,
                            9780504ULL, 1795265022ULL}) {
        if (a % n == 0) continue;
        std::uint64_t x = powmod(a, d, n);
        if (x == 1 || x == n - 1) continue;
        bool witness = true;
        for (int i = 1; i < s; ++i) {
            x = mulmod(x, x, n);
            if (x == n - 1) { witness = false; break; }
        }
        if (witness) return false;
    }
    return true;
}

std::uint64_t pollard(std::uint64_t n) {
    if (n % 2 == 0) return 2;
    if (n % 3 == 0) return 3;
    for (std::uint64_t c = 1; c < 64; ++c) {
        std::uint64_t x = 2, y = 2, d = 1;
        auto f = [&](std::uint64_t v) { return (mulmod(v, v, n) + c) % n; };
        while (d == 1) {
            x = f(x);
            y = f(f(y));
            const std::uint64_t diff = x > y ? x - y : y - x;
            d = std::gcd(diff, n);
        }
        if (d != n) return d;
    }
    return n;
}

void factor64(std::uint64_t n, std::map<std::uint64_t, int>& out, int depth = 0) {
    if (n == 1) return;
    if (isPrime64(n) || depth > 64) { ++out[n]; return; }
    std::uint64_t d = pollard(n);
    if (d == n || d == 1) { ++out[n]; return; }
    factor64(d, out, depth + 1);
    factor64(n / d, out, depth + 1);
}

bool parseInt(const std::string& text, long long* out) {
    const std::string t = detail::trim(text);
    if (t.empty()) return false;
    try {
        size_t used = 0;
        long long v = std::stoll(t, &used);
        if (used != t.size()) return false;
        *out = v;
        return true;
    } catch (...) {
        return false;
    }
}

long long perfectSquareRoot(long long n) {
    if (n < 0) return -1;
    long long r = static_cast<long long>(std::sqrt(static_cast<long double>(n)));
    if (r < 0) r = 0;
    // Compare with divisions so (r + 1) * (r + 1) cannot overflow near 2^63.
    while (r > 0 && r > n / r) --r;
    while (r + 1 <= n / (r + 1)) ++r;
    return r * r == n ? r : -1;
}

// Overflow-checked lcm.  Returns false when the result would not fit in int64;
// lcm(LLONG_MIN, 0) is 0, but any other LLONG_MIN input is refused because its
// absolute value has no int64 representation.
bool safeLcm(long long a, long long b, long long* out) {
    if (!out) return false;
    if (a == 0 || b == 0) {
        *out = 0;
        return true;
    }
    if (a == std::numeric_limits<long long>::min() ||
        b == std::numeric_limits<long long>::min())
        return false;
    const long long aa = std::llabs(a);
    const long long bb = std::llabs(b);
    const long long g = std::gcd(aa, bb);
    const long long q = aa / g;
    if (q > std::numeric_limits<long long>::max() / bb) return false;
    *out = q * bb;
    return true;
}

bool perfectSquareRational(const ode::Rational& r, long long* num, long long* den) {
    if (r.n < 0) return false;
    const long long a = perfectSquareRoot(r.n);
    const long long b = perfectSquareRoot(r.d);
    if (a < 0 || b < 0) return false;
    *num = a;
    *den = b;
    return true;
}

// sqrt(n/d) = sqrt(n*d)/d, then pull every square factor out of n*d.
Ex simplifyIntegerRoot(long long n, long long d, int k) {
    if (n < 0 && (k % 2 == 0)) return nullptr;
    if (d < 0) { n = -n; d = -d; }
    if (n == 0) return ode::Num(0);
    std::uint64_t absN = std::uint64_t(n < 0 ? -n : n);
    std::map<std::uint64_t, int> factors;
    factor64(absN, factors);
    long long outside = 1;
    long long inside = 1;
    for (const auto& [p, e] : factors) {
        const int q = e / k;
        const int r = e % k;
        for (int i = 0; i < q; ++i) outside *= static_cast<long long>(p);
        for (int i = 0; i < r; ++i) inside *= static_cast<long long>(p);
    }
    // Rational part: (n/d)^(1/k) = outside * inside^(1/k) / d^(1/k)
    long long dOut = 1, dIn = 1;
    std::uint64_t absD = std::uint64_t(d);
    std::map<std::uint64_t, int> df;
    factor64(absD, df);
    for (const auto& [p, e] : df) {
        const int q = e / k;
        const int r = e % k;
        for (int i = 0; i < q; ++i) dOut *= static_cast<long long>(p);
        for (int i = 0; i < r; ++i) dIn *= static_cast<long long>(p);
    }
    Ex result;
    if (inside == 1 && dIn == 1) {
        result = ode::Num(ode::Rational(outside, dOut));
        if (n < 0) result = ode::Mul(ode::Num(-1), result);
    } else {
        Ex rad = ode::Pow(ode::Num(ode::Rational(inside, dIn)),
                          ode::Num(ode::Rational(1, k)));
        result = ode::Mul(ode::Num(ode::Rational(outside, dOut)), rad);
        if (n < 0) result = ode::Mul(ode::Num(-1), result);
    }
    return ode::simplify(result);
}

// Try sqrt(a + b*sqrt(c)) = sqrt((a+d)/2) + sign*sqrt((a-d)/2).
Ex denest(const Ex& a, const Ex& b, const Ex& c) {
    if (!a->isNum() || !b->isNum() || !c->isNum()) return nullptr;
    const ode::Rational A = a->num, B = b->num, C = c->num;
    const ode::Rational disc = A * A - B * B * C;
    long long dn = 0, dd = 0;
    if (!perfectSquareRational(disc, &dn, &dd)) return nullptr;
    const ode::Rational d(dn, dd);
    const ode::Rational x = (A + d) / ode::Rational(2);
    const ode::Rational y = (A - d) / ode::Rational(2);
    if (x.n < 0 || y.n < 0) return nullptr;
    Ex sx = simplifyIntegerRoot(x.n, x.d, 2);
    Ex sy = simplifyIntegerRoot(y.n, y.d, 2);
    if (!sx || !sy) return nullptr;
    return B.n < 0 ? ode::Add(sx, ode::Mul(ode::Num(-1), sy)) : ode::Add(sx, sy);
}

Ex simplifyRadicals(const Ex& e) {
    if (!e) return e;
    if (e->isPow() && e->args.size() == 2) {
        const Ex base = simplifyRadicals(e->args[0]);
        const Ex exp = e->args[1];
        if (exp->isNum() && exp->num.n == 1 && exp->num.d > 1 && base->isNum()) {
            if (Ex root = simplifyIntegerRoot(base->num.n, base->num.d,
                                              int(exp->num.d)))
                return root;
            // Even root of a negative number has no real value.  Keep the
            // expression symbolic instead of letting simplifyExact(nullptr)
            // turn it into 0.
            return ode::Pow(base, exp);
        }
        if (exp->isNum() && exp->num.n == 1 && exp->num.d == 2) {
            // Nested radical: a + b*sqrt(c)
            if (base->isAdd() && base->args.size() == 2) {
                Ex a, b, c;
                for (const auto& term : base->args) {
                    if (term->isNum()) {
                        a = term;
                    } else if (term->isMul() && term->args.size() == 2) {
                        Ex m = term->args[0], r = term->args[1];
                        if (m->isNum() && r->isPow() && r->args.size() == 2 &&
                            r->args[0]->isNum() && r->args[1]->isNum() &&
                            r->args[1]->num.n == 1 && r->args[1]->num.d == 2) {
                            b = m;
                            c = r->args[0];
                        }
                    } else if (term->isPow() && term->args.size() == 2 &&
                               term->args[0]->isNum() && term->args[1]->isNum() &&
                               term->args[1]->num.n == 1 &&
                               term->args[1]->num.d == 2) {
                        // `a + sqrt(c)` has an implicit coefficient of one.
                        b = ode::Num(1);
                        c = term->args[0];
                    }
                }
                if (a && b && c) {
                    Ex d = denest(a, b, c);
                    if (d) return d;
                }
            }
            if (base->isNum()) {
                if (Ex root = simplifyIntegerRoot(base->num.n, base->num.d, 2))
                    return root;
                return ode::Pow(base, exp);
            }
        }
        if (exp->isNum() && exp->num.d == 1 && exp->num.n == 1) return base;
        std::vector<Ex> args;
        args.push_back(base);
        args.push_back(exp);
        return ode::Pow(args[0], args[1]);
    }
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    for (const auto& a : e->args) args.push_back(simplifyRadicals(a));
    if (e->isAdd()) return ode::Add(args);
    if (e->isMul()) return ode::Mul(args);
    if (e->isPow() && args.size() == 2) return ode::Pow(args[0], args[1]);
    if (e->isFunc()) return ode::Fn(e->name, args);
    return e;
}

std::string primeFactorText(long long n, Ex* expr, std::string* latex) {
    if (n == 0 || n == 1 || n == -1) {
        *expr = ode::Num(n);
        if (latex) *latex = std::to_string(n);
        return std::to_string(n);
    }
    const bool neg = n < 0;
    // Negating INT64_MIN is undefined, so take the magnitude in unsigned
    // arithmetic instead.
    const std::uint64_t absN = neg
        ? (std::uint64_t(0) - static_cast<std::uint64_t>(n))
        : static_cast<std::uint64_t>(n);
    std::map<std::uint64_t, int> f;
    factor64(absN, f);
    std::string text = neg ? "-1" : "";
    std::string tex = neg ? "-1" : "";
    for (const auto& [p, e] : f) {
        if (!text.empty()) text += " * ";
        text += std::to_string(p);
        if (e > 1) text += "^" + std::to_string(e);
        if (!tex.empty()) tex += " \\cdot ";
        tex += std::to_string(p);
        if (e > 1) tex += "^{" + std::to_string(e) + "}";
    }
    // Keep a symbolic product only when it stays factored; ode::Mul folds
    // numeric constants, so the canonical expression for these answers is a
    // list of prime powers and the plain text is authoritative.
    *expr = ode::Num(n);
    if (latex) *latex = tex;
    return text;
}

class NumberTheoryPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "NumberTheoryPlugin"; }
    int priority() const override { return 60; }

    bool can_handle(const SolveRequest& req) const override {
        const std::string& a = req.requested_action;
        if (a == "simplify") {
            // Numeric/constant simplification belongs here; a trigonometric
            // expression must reach the Fu pipeline.  Algebraic expressions
            // with a free variable go to PolyAlgebraPlugin, whose simplify
            // branch was otherwise unreachable at this priority.
            detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
            if (!p.ok || detail::hasTrig(p.expr)) return false;
            if (p.is_call && (p.call == "sqrt" || p.call == "root")) return true;
            bool constant = false;
            try { ode::evalReal(p.expr, {}, &constant); } catch (...) { constant = false; }
            return constant;
        }
        return a == "prime_factor" || a == "gcd" || a == "lcm" ||
               a == "isprime";
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        detail::ParsedInput p = detail::parseInput(req.expression, req.variable);
        if (!p.ok) return {};
        if (p.is_call) {
            if (p.call == "gcd" || p.call == "lcm") {
                if (p.call_args.size() < 2) return {};
                long long a = 0, b = 0;
                if (!parseInt(p.call_args[0], &a) || !parseInt(p.call_args[1], &b))
                    return {};
                if (a == std::numeric_limits<long long>::min() ||
                    b == std::numeric_limits<long long>::min())
                    return {};
                const long long g = std::gcd(std::llabs(a), std::llabs(b));
                long long value = g;
                if (p.call == "lcm") {
                    if (!safeLcm(a, b, &value)) {
                        SolveOutcome out;
                        out.handled = true;
                        out.closed_form = false;
                        out.numeric_only = false;
                        out.result_ir = req.input_ir;
                        out.result_expr = "numeric overflow";
                        out.result_latex = "\\text{numeric overflow}";
                        out.diagnostic_code = "exact.limit_exceeded";
                        return out;
                    }
                }
                auto out = detail::outcomeFor(req, ode::Num(value));
                detail::addStep(out, "Greatest common divisor",
                                "\\gcd(" + std::to_string(a) + "," + std::to_string(b) +
                                    ")=" + std::to_string(g),
                                "gcd.euclid");
                return out;
            }
            if (p.call == "prime_factor" || p.call == "factor_integer") {
                if (p.call_args.empty()) return {};
                long long n = 0;
                if (!parseInt(p.call_args[0], &n)) return {};
                Ex expr;
                std::string tex;
                const std::string text = primeFactorText(n, &expr, &tex);
                auto out = detail::outcomeFor(req, expr);
                out.result_expr = text;
                out.result_latex = tex;
                out.result_ir = *detail::irFromExpr(expr);
                detail::addStep(out, "Prime factorization", tex, "number.prime_factor");
                return out;
            }
            if (p.call == "isprime") {
                if (p.call_args.empty()) return {};
                long long n = 0;
                if (!parseInt(p.call_args[0], &n) || n < 0) return {};
                const bool prime = isPrime64(static_cast<std::uint64_t>(n));
                auto out = detail::outcomeFor(req, ode::Num(prime ? 1 : 0));
                detail::addStep(out, "Primality test", prime ? "prime" : "composite",
                                "number.miller_rabin");
                return out;
            }
            if (p.call == "sqrt" || p.call == "root") {
                if (p.call_args.empty()) return {};
                auto parsed = detail::parseInput(p.call_args[0], req.variable);
                if (!parsed.ok || !parsed.expr) return {};
                long long k = 2;
                if (p.call == "root" && p.call_args.size() >= 2 &&
                    !parseInt(p.call_args[1], &k))
                    return {};
                if (k < 2) return {};
                Ex value = simplifyRadicals(
                    ode::Pow(parsed.expr, ode::Num(ode::Rational(1, k))));
                value = detail::simplifyExact(value);
                auto out = detail::outcomeFor(req, value);
                detail::addStep(out, "Simplify the radical", detail::latex(value),
                                "number.radical_denesting");
                return out;
            }
        }
        Ex value = simplifyRadicals(p.expr);
        value = detail::simplifyExact(value);
        // Constant log identities such as ln(ab) - ln(a) - ln(b) cancel only
        // after the log expansion pass; keep it only when it reads shorter.
        Ex logs = detail::simplifyExact(ode::expandLogIdentities(p.expr));
        if (logs && (!value || detail::plain(logs).size() < detail::plain(value).size()))
            value = logs;
        auto out = detail::outcomeFor(req, value);
        out.next_actions = {"factor", "expand", "differentiate", "integrate"};
        return out;
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makeNumberTheoryPlugin() {
    return std::make_unique<NumberTheoryPlugin>();
}

} // namespace calc_kernel
