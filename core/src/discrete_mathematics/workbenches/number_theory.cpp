// infinit — discrete mathematics and probability workbenches: number_theory implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// Exact 128-bit product comparisons without a compiler-wide integer type:
// MSVC has no __int128, so two int64 factors are expanded into four 32-bit
// limbs and kept as two's-complement {high, low} halves.
void multiplyUnsigned64To128(unsigned long long a, unsigned long long b,
                             unsigned long long* high,
                             unsigned long long* low) {
    const unsigned long long a0 = a & 0xFFFFFFFFULL;
    const unsigned long long a1 = a >> 32;
    const unsigned long long b0 = b & 0xFFFFFFFFULL;
    const unsigned long long b1 = b >> 32;
    const unsigned long long p00 = a0 * b0;
    const unsigned long long p01 = a0 * b1;
    const unsigned long long p10 = a1 * b0;
    const unsigned long long p11 = a1 * b1;
    const unsigned long long mid =
        (p00 >> 32) + (p01 & 0xFFFFFFFFULL) + (p10 & 0xFFFFFFFFULL);
    *low = (p00 & 0xFFFFFFFFULL) | (mid << 32);
    *high = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
}

bool multiplyU128ByU64(unsigned long long aHigh, unsigned long long aLow,
                       unsigned long long factor,
                       unsigned long long* high, unsigned long long* low) {
    unsigned long long lowPartHigh = 0, lowPart = 0;
    unsigned long long highPartHigh = 0, highPart = 0;
    multiplyUnsigned64To128(aLow, factor, &lowPartHigh, &lowPart);
    multiplyUnsigned64To128(aHigh, factor, &highPartHigh, &highPart);
    if (highPartHigh != 0 ||
        lowPartHigh > std::numeric_limits<unsigned long long>::max() - highPart)
        return false;
    if (high) *high = lowPartHigh + highPart;
    if (low) *low = lowPart;
    return true;
}

void multiplySigned64To128(long long a, long long b,
                           unsigned long long* high,
                           unsigned long long* low) {
    const bool negative = (a < 0) != (b < 0);
    const unsigned long long ua =
        a < 0 ? 0ULL - static_cast<unsigned long long>(a)
              : static_cast<unsigned long long>(a);
    const unsigned long long ub =
        b < 0 ? 0ULL - static_cast<unsigned long long>(b)
              : static_cast<unsigned long long>(b);
    unsigned long long hi = 0, lo = 0;
    multiplyUnsigned64To128(ua, ub, &hi, &lo);
    if (negative) {
        lo = ~lo + 1ULL;
        hi = ~hi + (lo == 0 ? 1ULL : 0ULL);
    }
    *high = hi;
    *low = lo;
}

// True when a*x + b*y equals `expected` (all signed int64), computed without
// overflow in two's-complement 128-bit halves.
bool productSumEquals(long long a, long long x, long long b, long long y,
                      long long expected) {
    unsigned long long hi1 = 0, lo1 = 0, hi2 = 0, lo2 = 0;
    multiplySigned64To128(a, x, &hi1, &lo1);
    multiplySigned64To128(b, y, &hi2, &lo2);
    const unsigned long long lo = lo1 + lo2;
    const unsigned long long carry = lo < lo1 ? 1ULL : 0ULL;
    const unsigned long long hi = hi1 + hi2 + carry;
    const unsigned long long expectedLo =
        static_cast<unsigned long long>(expected);
    const unsigned long long expectedHi = expected < 0 ? ~0ULL : 0ULL;
    return hi == expectedHi && lo == expectedLo;
}

bool unsignedProductEquals(unsigned long long a, unsigned long long b,
                           unsigned long long c, unsigned long long d) {
    unsigned long long hi1 = 0, lo1 = 0, hi2 = 0, lo2 = 0;
    multiplyUnsigned64To128(a, b, &hi1, &lo1);
    multiplyUnsigned64To128(c, d, &hi2, &lo2);
    return hi1 == hi2 && lo1 == lo2;
}

// ----------------------------------------------------------- number theory
Result crtTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_crt");
    std::vector<Rational> moduli, residues;
    if (!parseRationalList(req.listText("moduli", "3,5,7"), &moduli) ||
        !parseRationalList(req.listText("residues", "2,3,2"), &residues)) {
        return codedFailure("bad_arguments");
    }
    if (moduli.empty() || moduli.size() != residues.size()) {
        return codedFailure("bad_arguments");
    }
    std::vector<Congruence> equations;
    for (std::size_t i = 0; i < moduli.size(); ++i) {
        if (moduli[i].d != 1 || residues[i].d != 1) {
            return codedFailure("bad_arguments");
        }
        if (moduli[i].n <= 0) return codedFailure("bad_arguments");
        equations.push_back(Congruence{residues[i].n, moduli[i].n});
    }
    std::string system;
    for (std::size_t i = 0; i < equations.size(); ++i) {
        if (i) system += ", ";
        system += "x = " + std::to_string(equations[i].rem) + " (mod " +
                  std::to_string(equations[i].mod) + ")";
    }
    addStep(r, "step.title.read_the_inputs", Sym(system),
            "step.note.standard_definition");

    // Merge the congruences pairwise.  The running modulus is the lcm of the
    // moduli seen so far; a pair is solvable exactly when gcd(M, m) divides
    // r - R.  Keeping the merge here lets each inverse be shown as a step.
    long long M = equations[0].mod;
    long long R = ((equations[0].rem % M) + M) % M;
    bool allInversesOk = true;
    for (std::size_t i = 1; i < equations.size(); ++i) {
        const long long m = equations[i].mod;
        const long long residue = ((equations[i].rem % m) + m) % m;
        const long long g = std::gcd(M, m);
        long long delta = 0;
        if (subOverflows(residue, R, &delta)) {
            return codedFailure("integer_overflow");
        }
        if (delta % g != 0) {
            Result fail = codedFailure("inconsistent_congruences");
            fail.errorDetail =
                "x = " + std::to_string(R) + " (mod " + std::to_string(M) +
                ") and x = " + std::to_string(residue) + " (mod " +
                std::to_string(m) + ") differ by " + std::to_string(delta) +
                ", which is not a multiple of gcd = " + std::to_string(g);
            return fail;
        }
        const long long Mg = M / g;
        const long long mg = m / g;
        long long inverse = 0, coefficient = 0, gcdValue = 0;
        if (!infinit::discrete::extendedGcd(Mg, mg, &gcdValue, &inverse,
                                            &coefficient) ||
            gcdValue != 1) {
            return codedFailure("integer_overflow");
        }
        inverse %= mg;
        if (inverse < 0) inverse += mg;
        long long inverseCheck = 0;
        const bool inverseOk =
            mg == 1 ||
            (infinit::discrete::modMultiply(Mg, inverse, mg, &inverseCheck) &&
             inverseCheck == 1);
        if (!inverseOk) return codedFailure("integer_overflow");
        allInversesOk = allInversesOk && inverseOk;

        // The extended-Euclid table behind this inverse, one line per
        // division.  It uses the same pair as `extendedGcd`, independently.
        std::ostringstream euclid;
        euclid << "extended Euclid(" << Mg << ", " << mg << "): ";
        long long euclidA = Mg, euclidB = mg;
        while (euclidB != 0) {
            const long long quotient = euclidA / euclidB;
            const long long remainder = euclidA % euclidB;
            euclid << euclidA << " = " << quotient << "*" << euclidB
                   << (remainder < 0 ? " - " : " + ")
                   << std::llabs(remainder) << "; ";
            euclidA = euclidB;
            euclidB = remainder;
        }
        euclid << "gcd = " << euclidA << ", inverse of " << Mg << " mod "
               << mg << " = " << inverse;
        addStep(r, "step.title.discrete_crt_euclid", Sym(euclid.str()),
                "step.note.discrete_crt_euclid");
        long long coeff = delta / g;
        coeff %= mg;
        if (coeff < 0) coeff += mg;
        long long k = 0;
        if (!infinit::discrete::modMultiply(coeff, inverse, mg, &k)) {
            return codedFailure("bad_arguments");
        }
        if (Mg > std::numeric_limits<long long>::max() / m) {
            return codedFailure("integer_overflow");
        }
        const long long lcm = Mg * m;
        long long offset = 0, merged = 0;
        if (mulOverflows(k, M, &offset) ||
            addOverflows(R, offset, &merged)) {
            return codedFailure("integer_overflow");
        }
        merged %= lcm;
        if (merged < 0) merged += lcm;

        addStep(r, "step.title.discrete_crt_merge",
                Sym("gcd(" + std::to_string(M) + ", " + std::to_string(m) +
                    ") = " + std::to_string(g) + ", inverse of " +
                    std::to_string(Mg) + " mod " + std::to_string(mg) +
                    " = " + std::to_string(inverse) + ", x = " +
                    std::to_string(merged) + " (mod " +
                    std::to_string(lcm) + ")"),
                "step.note.discrete_crt_merge");
        M = lcm;
        R = merged;
    }

    // The same system through the library must agree with the traced merge.
    Congruence solution;
    if (!infinit::discrete::solveGeneralCRT(equations, &solution)) {
        return codedFailure("inconsistent_congruences");
    }
    const bool agrees = solution.rem == R && solution.mod == M;
    bool satisfies = agrees;
    for (const auto& equation : equations) {
        const long long residue =
            ((equation.rem % equation.mod) + equation.mod) % equation.mod;
        if (R % equation.mod != residue) satisfies = false;
    }
    answerText(r, "x \u2261 " + std::to_string(R) + " (mod " +
                      std::to_string(M) + ")",
               "x \\equiv " + std::to_string(R) + " \\pmod{" +
                   std::to_string(M) + "}");
    addCheck(r, "check.discrete_crt_solution", satisfies);
    addCheck(r, "check.discrete_crt_modulus", agrees && M > 0);
    addCheck(r, "check.discrete_crt_inverse", allInversesOk);
    return r;
}

Result modInverseTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_modinv");
    long long a = 0, m = 0;
    if (!intParam(req, "a", 3, &a) || !intParam(req, "m", 11, &m)) {
        return codedFailure("bad_arguments");
    }
    if (m <= 1) return codedFailure("bad_arguments");
    long long inv = 0;
    if (!infinit::discrete::modInverse(a, m, &inv)) {
        return codedFailure("bad_arguments");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("a * a^{-1} = 1 (mod m)"), "step.note.standard_definition");
    answerExact(r, Rational(inv), std::to_string(a) + "^{-1} \\equiv " +
                                      std::to_string(inv) + " \\pmod{" +
                                      std::to_string(m) + "}");
    // Normalise a into [0, m) and multiply without the int64 overflow that a
    // raw (a % m) * inv would hit for large moduli.
    long long residue = 0;
    if (!infinit::discrete::modMultiply(a, inv, m, &residue)) {
        return codedFailure("bad_arguments");
    }
    addCheck(r, "check.values_are_consistent", residue == 1 % m);
    return r;
}

/// |v| without the overflow that `-LLONG_MIN` would cause.
unsigned long long magnitude64(long long v) {
    return v < 0 ? 0ULL - static_cast<unsigned long long>(v)
                 : static_cast<unsigned long long>(v);
}

/// `base + step t` with the sign written as an operator and the magnitude as a
/// digit string.  A signed int64 magnitude is not enough for -LLONG_MIN, so
/// the sign and unsigned magnitude are passed separately.
std::string linearTerm(long long base, bool negative,
                       unsigned long long magnitude) {
    std::string s = std::to_string(base);
    if (magnitude == 0) return s;
    s += negative ? " - " : " + ";
    s += std::to_string(magnitude);
    s += "t";
    return s;
}

Result gcdTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_gcd");
    long long a = 0, b = 0;
    // intParam falls back to the default when the text does not parse, which
    // is right for a slider but hides a typed mistake in a number workbench.
    // Parse the integer fields strictly instead: an unreadable value is bad
    // arguments, never a silent 48.
    const auto strictInteger = [&req](const char* key, long long fallback,
                                      long long* out) {
        const std::string text = trimCopy(req.text(key, ""));
        if (text.empty()) {
            *out = fallback;
            return true;
        }
        return parseExactInteger(text, out);
    };
    if (!strictInteger("a", 48, &a) || !strictInteger("b", 18, &b)) {
        return codedFailure("bad_arguments");
    }
    const std::string cText = trimCopy(req.text("c", ""));
    const bool wantsDiophantine = !cText.empty();
    long long c = 0;
    if (wantsDiophantine && !parseExactInteger(cText, &c)) {
        return codedFailure("bad_arguments");
    }
    if (a == 0 && b == 0) {
        Result fail = codedFailure("bad_arguments");
        fail.errorDetail = "gcd(0, 0) is undefined";
        return fail;
    }

    const std::string pair =
        "(" + std::to_string(a) + ", " + std::to_string(b) + ")";
    addStep(r, "step.title.read_the_inputs", Sym("gcd" + pair),
            "step.note.standard_definition");

    // Euclid on the magnitudes, largest first so the first line divides once.
    unsigned long long A = magnitude64(a);
    unsigned long long B = magnitude64(b);
    if (A < B) std::swap(A, B);
    std::ostringstream euclid;
    while (B != 0) {
        const unsigned long long q = A / B;
        const unsigned long long rem = A % B;
        euclid << A << " = " << q << "*" << B << " + " << rem << "; ";
        A = B;
        B = rem;
    }
    if (A > static_cast<unsigned long long>(std::numeric_limits<long long>::max())) {
        return codedFailure("integer_overflow");
    }
    const long long g = static_cast<long long>(A);
    euclid << "gcd = " << g;
    addStep(r, "step.title.discrete_gcd_euclid", Sym(euclid.str()),
            "step.note.discrete_gcd_euclid");

    // Bézout coefficients from the extended algorithm; the products are
    // checked in 128 bits so a 64-bit pair cannot overflow silently.
    long long eg = 0, x = 0, y = 0;
    if (!infinit::discrete::extendedGcd(a, b, &eg, &x, &y) || eg != g) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream identity;
    identity << g << " = ";
    identity << (a < 0 ? "(" + std::to_string(a) + ")" : std::to_string(a))
             << "*"
             << (x < 0 ? "(" + std::to_string(x) + ")" : std::to_string(x))
             << " + "
             << (b < 0 ? "(" + std::to_string(b) + ")" : std::to_string(b))
             << "*"
             << (y < 0 ? "(" + std::to_string(y) + ")" : std::to_string(y));
    addStep(r, "step.title.discrete_gcd_bezout", Sym(identity.str()),
            "step.note.discrete_gcd_bezout");
    addCheck(r, "check.discrete_gcd_divides", a % g == 0 && b % g == 0);
    addCheck(r, "check.discrete_gcd_bezout", productSumEquals(a, x, b, y, g));

    // lcm(a, b) = (|a| / g) * |b|, reduced before multiplying so the overflow
    // check never forms the full 128-bit product.
    const unsigned long long ua = magnitude64(a);
    const unsigned long long ub = magnitude64(b);
    const unsigned long long ug = static_cast<unsigned long long>(g);
    const unsigned long long lcmFactor = ua / ug;
    const unsigned long long lcmLimit =
        static_cast<unsigned long long>(std::numeric_limits<long long>::max());
    if (ub == 0 || lcmFactor <= lcmLimit / ub) {
        const unsigned long long lcm = lcmFactor * ub;
        addStep(r, "step.title.discrete_gcd_lcm",
                Sym("lcm(" + std::to_string(a) + ", " + std::to_string(b) +
                    ") = " + std::to_string(lcm)),
                "step.note.discrete_gcd_lcm");
        addCheck(r, "check.discrete_gcd_lcm",
                 unsignedProductEquals(ug, lcm, ua, ub));
    } else {
        r.warnings.push_back("warning.discrete_gcd_lcm_overflow");
    }

    // a x + b y = c has an integer solution exactly when g divides c, and then
    // x = x0 + (b/g) t, y = y0 - (a/g) t.
    if (wantsDiophantine) {
        const std::string equation = std::to_string(a) + "x + " +
                                     std::to_string(b) + "y = " +
                                     std::to_string(c);
        if (c % g != 0) {
            addStep(r, "step.title.discrete_gcd_diophantine", Sym(equation),
                    "warning.discrete_gcd_no_solution");
            r.warnings.push_back("warning.discrete_gcd_no_solution");
        } else {
            const long long scale = c / g;
            long long x0 = 0, y0 = 0;
            if (mulOverflows(x, scale, &x0) ||
                mulOverflows(y, scale, &y0)) {
                return codedFailure("integer_overflow");
            }
            const long long stepX = b / g;
            const bool stepXNegative = stepX < 0;
            const unsigned long long stepXMagnitude = magnitude64(stepX);
            const bool stepYNegative = a > 0;
            const unsigned long long stepYMagnitude = magnitude64(a) / ug;
            std::ostringstream solution;
            solution << "x = "
                     << linearTerm(x0, stepXNegative, stepXMagnitude)
                     << ", y = "
                     << linearTerm(y0, stepYNegative, stepYMagnitude);
            addStep(r, "step.title.discrete_gcd_diophantine", Sym(equation),
                    "step.note.discrete_gcd_diophantine");
            addStep(r, "step.title.discrete_gcd_solutions",
                    Sym(solution.str()),
                    "step.note.discrete_gcd_solution_family");
            addCheck(r, "check.discrete_gcd_diophantine",
                     productSumEquals(a, x0, b, y0, c));
        }
    }

    answerExact(r, Rational(g), "\\gcd" + pair + " = " + std::to_string(g));
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
