// infinit — finite fields F_p: Fermat/Wilson, quadratic residues, primitive
// roots and polynomial factorization over F_p.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

#include <cstdint>
#include <map>
#include <set>

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

namespace {

using FpPoly = std::vector<long long>;

struct FpExp {
    unsigned long long hi;
    unsigned long long lo;
};

long long fpNorm(long long v, long long p) {
    long long r = v % p;
    if (r < 0) r += p;
    return r;
}

void fpTrim(FpPoly& a) {
    while (!a.empty() && a.back() == 0) a.pop_back();
}

int fpDeg(const FpPoly& a) { return static_cast<int>(a.size()) - 1; }

bool fpIsOne(const FpPoly& a) {
    return a.size() == 1 && a[0] == 1;
}

long long fpMulScalar(long long a, long long b, long long p) {
    return fpNorm(a * b, p);
}

FpPoly fpAdd(const FpPoly& a, const FpPoly& b, long long p) {
    FpPoly out(std::max(a.size(), b.size()), 0);
    for (size_t i = 0; i < out.size(); ++i) {
        const long long x = i < a.size() ? a[i] : 0;
        const long long y = i < b.size() ? b[i] : 0;
        out[i] = fpNorm(x + y, p);
    }
    fpTrim(out);
    return out;
}

FpPoly fpSub(const FpPoly& a, const FpPoly& b, long long p) {
    FpPoly out(std::max(a.size(), b.size()), 0);
    for (size_t i = 0; i < out.size(); ++i) {
        const long long x = i < a.size() ? a[i] : 0;
        const long long y = i < b.size() ? b[i] : 0;
        out[i] = fpNorm(x - y, p);
    }
    fpTrim(out);
    return out;
}

FpPoly fpMul(const FpPoly& a, const FpPoly& b, long long p) {
    if (a.empty() || b.empty()) return {};
    FpPoly out(a.size() + b.size() - 1, 0);
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] == 0) continue;
        for (size_t j = 0; j < b.size(); ++j) {
            if (b[j] == 0) continue;
            out[i + j] = fpNorm(out[i + j] + a[i] * b[j], p);
        }
    }
    fpTrim(out);
    return out;
}

FpPoly fpScale(FpPoly a, long long c, long long p) {
    for (long long& x : a)
        x = fpMulScalar(x, c, p);
    fpTrim(a);
    return a;
}

FpPoly fpMonic(FpPoly a, long long p) {
    fpTrim(a);
    if (a.empty()) return a;
    long long inv = 0;
    if (!infinit::discrete::modInverse(a.back(), p, &inv)) return {};
    return fpScale(std::move(a), inv, p);
}

// Division with remainder; false only for a zero divisor or non-invertible
// leading coefficient (impossible over a prime field).
bool fpDivMod(const FpPoly& a, const FpPoly& b, long long p, FpPoly* q,
              FpPoly* r) {
    if (b.empty()) return false;
    long long inv = 0;
    if (!infinit::discrete::modInverse(b.back(), p, &inv)) return false;
    FpPoly rem = a;
    fpTrim(rem);
    FpPoly quot;
    if (fpDeg(rem) >= fpDeg(b)) {
        quot.assign(static_cast<size_t>(fpDeg(rem) - fpDeg(b) + 1), 0);
    }
    while (!rem.empty() && fpDeg(rem) >= fpDeg(b)) {
        const size_t shift = static_cast<size_t>(fpDeg(rem) - fpDeg(b));
        const long long coef = fpMulScalar(rem.back(), inv, p);
        quot[shift] = coef;
        for (size_t i = 0; i < b.size(); ++i) {
            const size_t idx = i + shift;
            rem[idx] = fpNorm(rem[idx] - coef * b[i], p);
        }
        fpTrim(rem);
    }
    fpTrim(quot);
    if (q) *q = std::move(quot);
    if (r) *r = std::move(rem);
    return true;
}

FpPoly fpMod(const FpPoly& a, const FpPoly& b, long long p) {
    FpPoly r;
    if (!fpDivMod(a, b, p, nullptr, &r)) return {};
    return r;
}

FpPoly fpQuo(const FpPoly& a, const FpPoly& b, long long p) {
    FpPoly q;
    if (!fpDivMod(a, b, p, &q, nullptr)) return {};
    return q;
}

FpPoly fpGcd(FpPoly a, FpPoly b, long long p) {
    fpTrim(a);
    fpTrim(b);
    while (!b.empty()) {
        FpPoly r = fpMod(a, b, p);
        a = std::move(b);
        b = std::move(r);
    }
    if (a.empty()) return a;
    return fpMonic(std::move(a), p);
}

FpPoly fpDeriv(const FpPoly& a, long long p) {
    if (a.size() <= 1) return {};
    FpPoly out(a.size() - 1, 0);
    for (size_t i = 1; i < a.size(); ++i) {
        out[i - 1] = fpNorm(
            a[i] * static_cast<long long>(i % static_cast<size_t>(p)), p);
    }
    fpTrim(out);
    return out;
}

FpPoly fpMulMod(const FpPoly& a, const FpPoly& b, const FpPoly& mod,
                long long p) {
    return fpMod(fpMul(a, b, p), mod, p);
}

FpPoly fpPowMod(FpPoly base, FpExp exp, const FpPoly& mod, long long p) {
    FpPoly result{1};
    if (mod.empty()) return {};
    if (mod.size() == 1) return {};
    base = fpMod(base, mod, p);
    while (exp.hi != 0 || exp.lo != 0) {
        if ((exp.lo & 1ULL) != 0) result = fpMulMod(result, base, mod, p);
        exp.lo = (exp.lo >> 1) | (exp.hi << 63);
        exp.hi >>= 1;
        if (exp.hi != 0 || exp.lo != 0) base = fpMulMod(base, base, mod, p);
    }
    return result;
}

bool fpFactorEqualDegree(const FpPoly& h0, int d, long long p,
                         std::vector<FpPoly>& out) {
    FpPoly h = fpMonic(h0, p);
    const int deg = fpDeg(h);
    if (deg == d) {
        out.push_back(std::move(h));
        return true;
    }
    if (deg < d || d <= 0) return false;
    uint64_t state = 0x9E3779B97F4A7C15ULL;
    for (size_t k : h) state = state * 6364136223846793005ULL + static_cast<uint64_t>(k) + 1;
    auto nextRandom = [&](FpPoly& a) {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        const size_t len = static_cast<size_t>(deg > 1 ? 1 + state % static_cast<uint64_t>(deg) : 1);
        a.assign(len, 0);
        for (size_t i = 0; i < len; ++i) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            a[i] = static_cast<long long>((state >> 33) % static_cast<uint64_t>(p));
        }
        fpTrim(a);
    };
    auto splitWith = [&](FpPoly a, bool& split) -> bool {
        fpTrim(a);
        if (a.empty()) return true;
        FpPoly g = fpGcd(h, a, p);
        if (fpDeg(g) > 0 && fpDeg(g) < deg) {
            FpPoly other = fpQuo(h, g, p);
            if (!fpFactorEqualDegree(g, d, p, out)) return false;
            if (!fpFactorEqualDegree(other, d, p, out)) return false;
            split = true;
            return true;
        }
        return true;
    };
    for (int attempt = 0; attempt < 128; ++attempt) {
        FpPoly a;
        nextRandom(a);
        bool split = false;
        if (!splitWith(a, split)) return false;
        if (split) return true;
        FpPoly b;
        if (p == 2) {
            FpPoly term = a;
            FpPoly sum = a;
            for (int i = 1; i < d; ++i) {
                term = fpPowMod(term, FpExp{0ULL, 2ULL}, h, p);
                sum = fpAdd(sum, term, p);
            }
            b = sum;
        } else {
            FpExp q{0ULL, 1ULL};
            bool overflow = false;
            for (int i = 0; i < d; ++i) {
                if (!multiplyU128ByU64(q.hi, q.lo,
                                       static_cast<unsigned long long>(p),
                                       &q.hi, &q.lo)) {
                    overflow = true;
                    break;
                }
            }
            if (overflow) return false;
            FpExp exp = q;
            if (exp.lo == 0) {
                exp.lo = ~0ULL;
                --exp.hi;
            } else {
                --exp.lo;
            }
            exp.lo = (exp.lo >> 1) | (exp.hi << 63);
            exp.hi >>= 1;
            b = fpPowMod(a, exp, h, p);
            b = fpSub(b, FpPoly{1}, p);
        }
        if (b.empty()) continue;
        split = false;
        if (!splitWith(b, split)) return false;
        if (split) return true;
    }
    // Deterministic fallback: try linear splittings x + c.
    for (long long c = 0; c < p && p <= 2000; ++c) {
        FpPoly a{c, 1};
        bool split = false;
        if (!splitWith(a, split)) return false;
        if (split) return true;
    }
    return false;
}

bool fpFactorSquareFree(const FpPoly& f, long long p,
                        std::vector<FpPoly>& out) {
    FpPoly rem = fpMonic(f, p);
    int d = 1;
    FpPoly xp{0, 1};
    while (!rem.empty() && 2 * d <= fpDeg(rem)) {
        xp = fpPowMod(
            xp, FpExp{0ULL, static_cast<unsigned long long>(p)}, rem, p);
        FpPoly diff = fpSub(xp, FpPoly{0, 1}, p);
        FpPoly h = fpGcd(rem, diff, p);
        if (fpDeg(h) > 0) {
            if (!fpFactorEqualDegree(h, d, p, out)) return false;
            rem = fpQuo(rem, h, p);
            if (!rem.empty()) xp = fpMod(xp, rem, p);
        }
        ++d;
    }
    if (fpDeg(rem) > 0) out.push_back(fpMonic(rem, p));
    return true;
}

bool fpPthRoot(const FpPoly& f, long long p, FpPoly* out) {
    FpPoly root;
    for (size_t i = 0; i < f.size(); ++i) {
        if (f[i] == 0) continue;
        if (i % static_cast<size_t>(p) != 0) return false;
        const size_t j = i / static_cast<size_t>(p);
        if (root.size() <= j) root.resize(j + 1, 0);
        root[j] = f[i];
    }
    fpTrim(root);
    if (root.empty()) return false;
    *out = fpMonic(std::move(root), p);
    return true;
}

bool fpSquareFreeDecomposition(const FpPoly& f0, long long p,
                               std::vector<std::pair<FpPoly, int>>& out) {
    FpPoly f = fpMonic(f0, p);
    if (fpDeg(f) <= 0) return true;
    if (fpDeg(f) == 1) {
        out.push_back({std::move(f), 1});
        return true;
    }
    FpPoly deriv = fpDeriv(f, p);
    if (deriv.empty()) {
        FpPoly root;
        if (!fpPthRoot(f, p, &root)) return false;
        std::vector<std::pair<FpPoly, int>> sub;
        if (!fpSquareFreeDecomposition(root, p, sub)) return false;
        for (auto& item : sub) {
            if (item.second > 1000000 / p) return false;
            item.second *= static_cast<int>(p);
            out.push_back(std::move(item));
        }
        return true;
    }
    FpPoly c = fpGcd(f, deriv, p);
    FpPoly w = fpQuo(f, c, p);
    int mult = 1;
    while (!fpIsOne(w)) {
        if (w.empty()) return false;
        FpPoly y = fpGcd(w, c, p);
        FpPoly z = fpQuo(w, y, p);
        if (fpDeg(z) > 0) {
            std::vector<FpPoly> irr;
            if (!fpFactorSquareFree(fpMonic(z, p), p, irr)) return false;
            for (auto& factor : irr)
                out.push_back({std::move(factor), mult});
        }
        FpPoly nextC = fpQuo(c, y, p);
        w = std::move(y);
        c = std::move(nextC);
        ++mult;
        if (mult > 1000000) return false;
    }
    if (!c.empty() && !fpIsOne(c)) {
        FpPoly root;
        if (!fpPthRoot(c, p, &root)) return false;
        std::vector<std::pair<FpPoly, int>> sub;
        if (!fpSquareFreeDecomposition(root, p, sub)) return false;
        for (auto& item : sub) {
            if (item.second > 1000000 / p) return false;
            item.second *= static_cast<int>(p);
            out.push_back(std::move(item));
        }
    }
    return true;
}

long long fpEval(const FpPoly& f, long long x, long long p) {
    long long value = 0;
    for (size_t i = f.size(); i-- > 0;)
        value = fpNorm(value * x + f[i], p);
    return value;
}

std::string fpPolyText(const FpPoly& f, long long p, bool monicLinear) {
    if (f.empty()) return "0";
    if (monicLinear && f.size() == 2 && f[1] == 1) {
        const long long root = fpNorm(-f[0], p);
        if (root == 0) return "x";
        return "x - " + std::to_string(root);
    }
    std::ostringstream out;
    bool first = true;
    for (int k = fpDeg(f); k >= 0; --k) {
        const long long c = f[static_cast<size_t>(k)];
        if (c == 0) continue;
        if (!first) out << " + ";
        if (k == 0 || c != 1) out << c;
        if (k > 0) {
            out << "x";
            if (k > 1) out << "^" << k;
        }
        first = false;
    }
    return out.str().empty() ? "0" : out.str();
}

bool fpFactorAll(const FpPoly& original, long long p,
                 std::vector<std::pair<FpPoly, int>>& factors,
                 long long* lcOut) {
    FpPoly src = original;
    fpTrim(src);
    if (fpDeg(src) < 1) return false;
    const long long lc = src.back();
    long long inv = 0;
    if (!infinit::discrete::modInverse(lc, p, &inv)) return false;
    FpPoly monic = fpScale(src, inv, p);
    if (!fpSquareFreeDecomposition(monic, p, factors)) return false;
    // Canonical order: by degree, then linear root, then coefficients.
    std::sort(factors.begin(), factors.end(),
              [p](const std::pair<FpPoly, int>& A,
                   const std::pair<FpPoly, int>& B) {
                  const int da = fpDeg(A.first), db = fpDeg(B.first);
                  if (da != db) return da < db;
                  if (da == 1) {
                      const long long ra = fpNorm(-A.first[0], p);
                      const long long rb = fpNorm(-B.first[0], p);
                      if (ra != rb) return ra < rb;
                  }
                  return A.first < B.first;
              });
    *lcOut = lc;
    return true;
}

} // namespace

Result finiteFieldTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_finite_field");
    const std::string task = lowerCopy(
        trimCopy(req.text("task", req.text("mode", req.text("case", "fermat_wilson")))));
    auto primeCheck = [&](long long p) {
        return p >= 2 && p <= 200000 &&
               infinit::discrete::isPrime(static_cast<unsigned long long>(p));
    };

    if (task == "fermat_wilson") {
        long long a = 0, p = 0;
        if (!intParam(req, "a", 3, &a) || !intParam(req, "p", 101, &p))
            return codedFailure("bad_arguments");
        if (p < 3 || !primeCheck(p) || ((a % p) + p) % p == 0)
            return codedFailure("bad_arguments");
        const long long reduced = ((a % p) + p) % p;
        long long fermatResidue = 0;
        if (!infinit::discrete::modPow(reduced, static_cast<unsigned long long>(p - 1),
                                       p, &fermatResidue))
            return codedFailure("bad_arguments");
        long long factorial = 1 % p;
        for (long long k = 2; k < p; ++k)
            factorial = fpMulScalar(factorial, k, p);
        const bool fermatOk = fermatResidue == 1 % p;
        const bool wilsonOk = factorial == (p - 1) % p;
        const bool bothOk = infinit::discrete::fermatWilsonCheck(a, p);
        addStep(r, "step.title.discrete_finite_fermat",
                Sym(std::to_string(reduced) + "^(p-1) mod p = " +
                    std::to_string(fermatResidue) + " with p = " +
                    std::to_string(p)),
                "step.note.discrete_finite_fermat");
        addStep(r, "step.title.discrete_finite_wilson",
                Sym("(p-1)! = " + std::to_string(p - 1) + "! mod " +
                    std::to_string(p) + " = " + std::to_string(factorial)),
                "step.note.discrete_finite_wilson");
        answerText(r,
                   "p = " + std::to_string(p) + ": " + std::to_string(reduced) +
                       "^(p-1) = " + std::to_string(fermatResidue) +
                       " (mod p), (p-1)! = " + std::to_string(factorial) +
                       " = -1 (mod p)",
                   "p=" + std::to_string(p) + ":\\ " +
                       std::to_string(reduced) + "^{p-1}\\equiv " +
                       std::to_string(fermatResidue) + ",\\quad (p-1)!\\equiv " +
                       std::to_string(factorial) + "\\pmod{" +
                       std::to_string(p) + "}");
        addCheck(r, "check.discrete_finite_fermat", fermatOk, "", "",
                 "a^(p-1) = 1 (mod p)");
        addCheck(r, "check.discrete_finite_wilson", wilsonOk, "", "",
                 "(p-1)! = -1 (mod p)");
        addCheck(r, "check.discrete_finite_fermat_wilson", bothOk, "", "",
                 "engine agrees with the independent modular computation");
        return r;
    }

    if (task == "quadratic_residue") {
        long long a = 0, p = 0;
        if (!intParam(req, "a", 3, &a) || !intParam(req, "p", 7, &p))
            return codedFailure("bad_arguments");
        if (p < 3 || !primeCheck(p)) return codedFailure("bad_arguments");
        const long long reduced = ((a % p) + p) % p;
        int symbol = infinit::discrete::legendreSymbol(a, p);
        long long eulerResidue = 0;
        if (!infinit::discrete::modPow(reduced, static_cast<unsigned long long>((p - 1) / 2),
                                       p, &eulerResidue))
            return codedFailure("bad_arguments");
        int eulerSymbol = 0;
        if (reduced == 0) eulerSymbol = 0;
        else if (eulerResidue == 1) eulerSymbol = 1;
        else if (eulerResidue == static_cast<long long>(p - 1)) eulerSymbol = -1;
        const bool eulerOk = eulerSymbol == symbol;
        bool squareExists = false;
        long long root = -1;
        for (long long x = 0; x < p; ++x) {
            if (fpMulScalar(x, x, p) == reduced) {
                squareExists = true;
                root = x;
                break;
            }
        }
        const bool rootOk = symbol == 0 ? (reduced == 0)
                                          : (symbol == 1 ? (squareExists &&
                                                            fpMulScalar(root, root, p) == reduced)
                                                         : !squareExists);
        addStep(r, "step.title.discrete_finite_euler",
                Sym("Euler criterion: (" + std::to_string(reduced) + "/" +
                    std::to_string(p) + ") = " + std::to_string(reduced) +
                    "^((" + std::to_string(p) + "-1)/2) mod " +
                    std::to_string(p) + " = " + std::to_string(eulerResidue)),
                "step.note.discrete_finite_euler");
        answerText(r,
                   "Legendre(" + std::to_string(reduced) + "/" +
                       std::to_string(p) + ") = " + std::to_string(symbol) +
                       (symbol == 1 ? " (quadratic residue)"
                                    : symbol == -1 ? " (non-residue)"
                                                   : " (zero)"),
                   "\\left(\\frac{" + std::to_string(reduced) + "}{" +
                       std::to_string(p) + "}\\right) = " +
                       std::to_string(symbol));
        addCheck(r, "check.discrete_finite_euler", eulerOk, "", "",
                 "Euler's criterion agrees with the Legendre symbol");
        addCheck(r, "check.discrete_finite_square_root", rootOk, "", "",
                 "exhaustive squares match the residue class");
        return r;
    }

    if (task == "primitive_root") {
        long long p = 0;
        if (!intParam(req, "p", 11, &p)) return codedFailure("bad_arguments");
        if (p < 2 || !primeCheck(p)) return codedFailure("bad_arguments");
        if (p > 200000) return codedFailure("number_too_large");
        long long g = 0;
        if (!infinit::discrete::primitiveRoot(p, &g))
            return codedFailure("number_too_large");
        std::map<long long, int> fac;
        if (p > 2) {
            long long pm1 = p - 1;
            if (!infinit::discrete::factorize(pm1, &fac))
                return codedFailure("number_too_large");
        }
        bool factorOk = true;
        if (p > 2) {
            for (const auto& [q, e] : fac) {
                (void)e;
                long long val = 0;
                if (!infinit::discrete::modPow(g, static_cast<unsigned long long>((p - 1) / q),
                                               p, &val) || val == 1) {
                    factorOk = false;
                    break;
                }
            }
        }
        long long powOrder = 0;
        const bool powOk = infinit::discrete::modPow(
            g, static_cast<unsigned long long>(p - 1), p, &powOrder) &&
            powOrder == 1 % p;
        long long order = 0;
        if (p <= 200000) {
            long long cur = 1 % p;
            for (long long k = 1; k <= p; ++k) {
                cur = fpMulScalar(cur, g, p);
                if (cur == 1 % p) {
                    order = k;
                    break;
                }
            }
        }
        const bool orderOk = order == p - 1;
        long long sum = 0;
        if (p <= 200000) {
            long long cur = 1 % p;
            for (long long k = 0; k < p - 1; ++k) {
                sum = (sum + cur) % p;
                cur = fpMulScalar(cur, g, p);
            }
        }
        const bool sumOk = sum == 0;
        addStep(r, "step.title.discrete_finite_primitive_root",
                Sym("g = " + std::to_string(g) + " generates F_" +
                    std::to_string(p) + "^* with order p-1 = " +
                    std::to_string(p - 1)),
                "step.note.discrete_finite_primitive_root");
        answerText(r, "primitive root modulo " + std::to_string(p) + ": g = " +
                          std::to_string(g),
                   "\\text{primitive root mod }" + std::to_string(p) +
                       ":\\ g = " + std::to_string(g));
        addCheck(r, "check.discrete_finite_primitive_generator", factorOk && powOk,
                 "", "", "g^(p-1) = 1 and g^((p-1)/q) != 1 for each q | p-1");
        addCheck(r, "check.discrete_finite_primitive_order", orderOk, "", "",
                 "the multiplicative order is exactly p - 1");
        addCheck(r, "check.discrete_finite_group_sum", sumOk, "", "",
                 "the sum over F_p^* is 0 (mod p)");
        return r;
    }

    if (task == "poly_factor_fp") {
        const std::string polyText = trimCopy(req.text("poly", "x^2 - 1"));
        const std::string var = trimCopy(req.text("var", "x"));
        long long p = 0;
        if (!intParam(req, "p", 7, &p)) return codedFailure("bad_arguments");
        if (p < 2 || !primeCheck(p)) return codedFailure("bad_arguments");
        if (polyText.empty() || var.size() != 1) return codedFailure("bad_arguments");
        Ex parsed;
        try {
            parsed = expand(parseExpr(polyText));
        } catch (...) {
            return codedFailure("bad_arguments");
        }
        std::vector<Ex> coeffs;
        if (!polyCoeffs(parsed, var, coeffs)) return codedFailure("bad_arguments");
        FpPoly coefficients;
        coefficients.reserve(coeffs.size());
        for (const Ex& c : coeffs) {
            if (!c || !c->isNum()) return codedFailure("bad_arguments");
            const Rational& rat = c->num;
            long long num = fpNorm(rat.n, p);
            if (rat.d != 1) {
                long long inv = 0;
                if (!infinit::discrete::modInverse(rat.d, p, &inv))
                    return codedFailure("bad_arguments");
                num = fpMulScalar(num, inv, p);
            }
            coefficients.push_back(num);
        }
        fpTrim(coefficients);
        if (fpDeg(coefficients) < 1 || fpDeg(coefficients) > 24)
            return codedFailure("bad_arguments");
        std::vector<std::pair<FpPoly, int>> factors;
        long long lc = 1;
        if (!fpFactorAll(coefficients, p, factors, &lc))
            return codedFailure("number_too_large");
        if (factors.empty()) return codedFailure("bad_arguments");
        FpPoly product{1};
        int degreeSum = 0;
        for (const auto& item : factors) {
            FpPoly power{1};
            for (int k = 0; k < item.second; ++k)
                power = fpMul(power, item.first, p);
            product = fpMul(product, power, p);
            degreeSum += fpDeg(item.first) * item.second;
        }
        const FpPoly scaled = fpScale(product, lc, p);
        const bool productOk = scaled == coefficients;
        const bool degreeOk = degreeSum == fpDeg(coefficients);
        std::ostringstream factorText;
        for (size_t i = 0; i < factors.size(); ++i) {
            if (i) factorText << "";
            factorText << "(" << fpPolyText(factors[i].first, p, true) << ")";
            if (factors[i].second > 1)
                factorText << "^" << factors[i].second;
        }
        const std::string lhs = fpPolyText(coefficients, p, false);
        const std::string lhsScaled =
            (lc == 1 ? std::string() : std::to_string(lc) + "*") + lhs;
        addStep(r, "step.title.discrete_finite_poly_factor",
                Sym(lhsScaled + " = " +
                    (lc == 1 ? std::string() : std::to_string(lc) + "*") +
                    factorText.str() + " (mod " + std::to_string(p) + ")"),
                "step.note.discrete_finite_poly_factor");
        answerText(r,
                   lhsScaled + " = " +
                       (lc == 1 ? std::string() : std::to_string(lc) + "*") +
                       factorText.str() + " (mod " + std::to_string(p) + ")",
                   "\\text{over }\\mathbb{F}_{" + std::to_string(p) + "}:\\ " +
                       factorText.str());
        addCheck(r, "check.discrete_finite_poly_product", productOk, "", "",
                 "multiplying the factors reproduces the input polynomial mod p");
        addCheck(r, "check.discrete_finite_poly_degree", degreeOk, "", "",
                 "degrees with multiplicity add up to the input degree");
        return r;
    }

    return codedFailure("bad_arguments");
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
