// infinit — exact symbolic expression core
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace ode {

struct OverflowError : std::runtime_error {
    explicit OverflowError(const std::string& s) : std::runtime_error(s) {}
};

// An engine failure with a stable machine-readable code.  The message is the
// user-facing sentence; `detail` keeps the technical text for logs.
struct EngineError : std::runtime_error {
    std::string code;
    std::string detail;
    EngineError(std::string c, std::string message, std::string d = "")
        : std::runtime_error(std::move(message)), code(std::move(c)), detail(std::move(d)) {}
};

// -INT64_MIN is not representable in int64.  Negating it is undefined
// behaviour that UBSan flags and that yields a silently wrong sign, so the
// few places that can meet it refuse instead.
inline long long negatedOrThrow(long long v) {
    if (v == INT64_MIN) throw OverflowError("integer coefficient too large");
    return -v;
}

// ---------------------------------------------------------------- Rational
struct Rational {
    long long n = 0, d = 1;

    Rational() = default;
    Rational(long long v) : n(v), d(1) {}                      // NOLINT
    Rational(long long a, long long b) : n(a), d(b) { norm(); }

    static Rational fromDouble(double v, long long maxDen = 1000000000LL) {
        // exact rational approximation (Stern–Brocot style, bounded denominator)
        if (!std::isfinite(v)) return Rational(0);
        bool neg = v < 0; v = std::fabs(v);
        // Past 2^53 a double has no fractional part; past the int64 range it
        // has no exact representation at all.  Converting it would be
        // undefined behaviour and could wrap to INT64_MIN.
        if (v >= 9.0e18) throw OverflowError("number too large for an exact rational");
        if (v >= 9007199254740992.0) {
            const long long whole = (long long)v;
            return neg ? Rational(negatedOrThrow(whole)) : Rational(whole);
        }
        long long ip = (long long)std::floor(v);
        double frac = v - (double)ip;
        long long bestN = 0, bestD = 1; double bestErr = 1e18;
        // continued fractions
        double x = frac;
        long long p0 = 0, q0 = 1, p1 = 1, q1 = 0;
        for (int i = 0; i < 40 && x > 1e-15; ++i) {
            long long a = (long long)std::floor(x);
            long long p2 = a * p1 + p0, q2 = a * q1 + q0;
            if (q2 > maxDen) break;
            p0 = p1; q0 = q1; p1 = p2; q1 = q2;
            double approx = (double)p1 / (double)q1;
            double err = std::fabs(approx - frac);
            if (err < bestErr) { bestErr = err; bestN = p1; bestD = q1; }
            if (err < 1e-14) break;
            x = 1.0 / (x - (double)a);
        }
        if (bestD == 0) { bestN = 0; bestD = 1; }
        // ip * bestD can exceed int64 for a large integral part, so the
        // numerator is built in 128 bits and range-checked before the cast.
#if defined(__SIZEOF_INT128__)
        const __int128 wideNum = (__int128)ip * bestD + bestN;
        if (wideNum > (__int128)INT64_MAX || wideNum < (__int128)INT64_MIN)
            throw OverflowError("integer coefficient too large");
        Rational r((long long)wideNum, bestD);
#else
        // MSVC and 32-bit ARM have no __int128 and MSVC has no GCC builtins
        // either, so check the multiply-add with plain integer division.
        // bestD > 0 and bestN is in [0, bestD), so only a positive overflow
        // is possible after the multiplication.
        if (bestD <= 0 || ip > (INT64_MAX - bestN) / bestD ||
            ip < INT64_MIN / bestD)
            throw OverflowError("integer coefficient too large");
        const long long num = ip * bestD + bestN;
        Rational r(num, bestD);
#endif
        return neg ? Rational(negatedOrThrow(r.n), r.d) : r;
    }

    void norm() {
        if (d == 0) throw std::runtime_error("division by zero");
        if (d < 0) { n = negatedOrThrow(n); d = negatedOrThrow(d); }
        // gcd in unsigned arithmetic so that n == INT64_MIN cannot overflow.
        const unsigned long long un =
            n < 0 ? 0ULL - (unsigned long long)n : (unsigned long long)n;
        const unsigned long long g = std::gcd(un, (unsigned long long)d);
        if (g > 1) {
            n /= (long long)g;
            d /= (long long)g;
        }
    }
    double toDouble() const { return (double)n / (double)d; }
    bool isZero() const { return n == 0; }
    bool isOne() const { return n == 1 && d == 1; }
    bool isInt() const { return d == 1; }
    bool isNeg() const { return n < 0; }
    Rational abs() const { return Rational(n < 0 ? negatedOrThrow(n) : n, d); }
    Rational inv() const {
        if (n == 0) throw std::runtime_error("division by zero");
        return Rational(d, n);
    }
    explicit operator double() const { return toDouble(); }
};

// Portable overflow-checked arithmetic: __int128 is not available on every
// compiler (MSVC has no 128-bit integer type), so GCC and Clang use their
// builtins and the fallback checks the exact result in 64 bits.  The
// fallback is always available and still writes the wrapped value to `out`,
// matching the builtins.  INFINIT_PORTABLE_OVERFLOW forces it for testing.
inline bool mulOverflows(long long x, long long y, long long* out) {
#if (defined(__GNUC__) || defined(__clang__)) && \
    !defined(INFINIT_PORTABLE_OVERFLOW)
    return __builtin_mul_overflow(x, y, out);
#else
    const bool negative = (x < 0) != (y < 0);
    const unsigned long long ux =
        x < 0 ? 0ULL - static_cast<unsigned long long>(x)
              : static_cast<unsigned long long>(x);
    const unsigned long long uy =
        y < 0 ? 0ULL - static_cast<unsigned long long>(y)
              : static_cast<unsigned long long>(y);
    const unsigned long long limit =
        negative ? static_cast<unsigned long long>(INT64_MAX) + 1ULL
                 : static_cast<unsigned long long>(INT64_MAX);
    const bool overflow = uy != 0 && ux > limit / uy;
    const unsigned long long wrapped =
        negative ? 0ULL - ux * uy : ux * uy;
    if (out != nullptr) *out = static_cast<long long>(wrapped);
    return overflow;
#endif
}
inline bool addOverflows(long long x, long long y, long long* out) {
#if (defined(__GNUC__) || defined(__clang__)) && \
    !defined(INFINIT_PORTABLE_OVERFLOW)
    return __builtin_add_overflow(x, y, out);
#else
    const unsigned long long ux = static_cast<unsigned long long>(x);
    const unsigned long long uy = static_cast<unsigned long long>(y);
    const unsigned long long sum = ux + uy;
    const bool overflow = (((ux ^ sum) & (uy ^ sum)) >> 63) != 0;
    if (out != nullptr) *out = static_cast<long long>(sum);
    return overflow;
#endif
}
inline bool subOverflows(long long x, long long y, long long* out) {
#if (defined(__GNUC__) || defined(__clang__)) && \
    !defined(INFINIT_PORTABLE_OVERFLOW)
    return __builtin_sub_overflow(x, y, out);
#else
    const unsigned long long ux = static_cast<unsigned long long>(x);
    const unsigned long long uy = static_cast<unsigned long long>(y);
    const unsigned long long difference = ux - uy;
    const bool overflow = (((ux ^ uy) & (ux ^ difference)) >> 63) != 0;
    if (out != nullptr) *out = static_cast<long long>(difference);
    return overflow;
#endif
}

// Exact arithmetic on 128-bit intermediates where the ABI provides them.
// A 6x6 integer determinant is small, but a cofactor expansion multiplies
// large minors on the way there; computing the product in 128 bits and
// reducing before the int64 check keeps ordinary 6x6 matrices exact instead
// of refusing them as an overflow.  32-bit ARM has no __int128 and keeps the
// checked 64-bit path.
#if defined(__SIZEOF_INT128__)
using WideInt = __int128;
inline WideInt wideGcd(WideInt a, WideInt b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        WideInt t = a % b;
        a = b;
        b = t;
    }
    return a;
}
inline Rational rationalFromWide(WideInt n, WideInt d) {
    if (d == 0) throw std::runtime_error("division by zero");
    if (d < 0) {
        n = -n;
        d = -d;
    }
    const WideInt g = wideGcd(n, d);
    if (g > 1) {
        n /= g;
        d /= g;
    }
    if (n > (WideInt)INT64_MAX || n < (WideInt)INT64_MIN ||
        d > (WideInt)INT64_MAX)
        throw OverflowError("integer coefficient too large");
    Rational r;
    r.n = (long long)n;
    r.d = (long long)d;
    return r;
}
#endif

// Defined below; the 32-bit path of productOfRationals needs the declaration
// because a non-dependent call is looked up at template/parse point.
inline Rational operator*(Rational a, Rational b);

// Multiply a whole product of rational factors in one wide accumulator.
// Reducing only at the end keeps products like (a/C)*(a/C)*M exact: the
// pairwise product a^2/C^2 alone can exceed int64 while a^2*M/C^2 fits.
inline Rational productOfRationals(const std::vector<Rational>& v) {
#if defined(__SIZEOF_INT128__)
    WideInt n = 1, d = 1;
    for (const auto& r : v) {
        if (__builtin_mul_overflow(n, (WideInt)r.n, &n) ||
            __builtin_mul_overflow(d, (WideInt)r.d, &d))
            throw OverflowError("integer coefficient too large");
    }
    return rationalFromWide(n, d);
#else
    Rational out(1);
    for (const auto& r : v) out = out * r;
    return out;
#endif
}

inline Rational operator+(Rational a, Rational b) {
#if defined(__SIZEOF_INT128__)
    return rationalFromWide((WideInt)a.n * b.d + (WideInt)b.n * a.d,
                            (WideInt)a.d * b.d);
#else
    long long t1 = 0, t2 = 0, n = 0, d = 0;
    if (mulOverflows(a.n, b.d, &t1) || mulOverflows(b.n, a.d, &t2) ||
        addOverflows(t1, t2, &n) || mulOverflows(a.d, b.d, &d))
        throw OverflowError("integer coefficient too large");
    return Rational(n, d);
#endif
}
inline Rational operator-(Rational a, Rational b) {
#if defined(__SIZEOF_INT128__)
    return rationalFromWide((WideInt)a.n * b.d - (WideInt)b.n * a.d,
                            (WideInt)a.d * b.d);
#else
    long long t1 = 0, t2 = 0, n = 0, d = 0;
    if (mulOverflows(a.n, b.d, &t1) || mulOverflows(b.n, a.d, &t2) ||
        subOverflows(t1, t2, &n) || mulOverflows(a.d, b.d, &d))
        throw OverflowError("integer coefficient too large");
    return Rational(n, d);
#endif
}
inline Rational operator-(Rational a) { return Rational(negatedOrThrow(a.n), a.d); }
inline Rational operator*(Rational a, Rational b) {
#if defined(__SIZEOF_INT128__)
    return rationalFromWide((WideInt)a.n * b.n, (WideInt)a.d * b.d);
#else
    long long n = 0, d = 0;
    if (mulOverflows(a.n, b.n, &n) || mulOverflows(a.d, b.d, &d))
        throw OverflowError("integer coefficient too large");
    return Rational(n, d);
#endif
}
inline Rational operator/(Rational a, Rational b) {
    if (b.n == 0) throw std::runtime_error("division by zero");
    return a * b.inv();
}
inline bool operator==(Rational a, Rational b) { return a.n == b.n && a.d == b.d; }
inline bool operator!=(Rational a, Rational b) { return !(a == b); }
inline bool operator<(Rational a, Rational b) {
#if defined(__SIZEOF_INT128__)
    // Cross-multiply in 128 bits: each factor is a normalised int64, so both
    // products fit (|n|, d <= 2^63-1  =>  |n*d| <= ~2^126).  This is exact,
    // unlike a floating-point comparison.
    return (WideInt)a.n * (WideInt)b.d < (WideInt)b.n * (WideInt)a.d;
#else
    long long l = 0, r = 0;
    if (mulOverflows(a.n, b.d, &l) || mulOverflows(b.n, a.d, &r)) {
        // 32-bit targets have no 128-bit product; long double is the only
        // remaining fallback for extreme magnitudes.
        return (long double)a.n * (long double)b.d <
               (long double)b.n * (long double)a.d;
    }
    return l < r;
#endif
}

std::string rationalToString(Rational r); // "3", "-1/2"

// ---------------------------------------------------------------- Expr
enum class Kind { Num, Sym, Add, Mul, Pow, Func };

struct Expr;
using Ex = std::shared_ptr<const Expr>;

struct Expr {
    Kind kind = Kind::Num;
    Rational num;
    std::string name;      // Sym name / Func name
    std::vector<Ex> args;  // Add, Mul, Pow [base, exp], Func args

    bool isNum() const { return kind == Kind::Num; }
    bool isNum(long long v) const { return kind == Kind::Num && num.n == v && num.d == 1; }
    bool isSym() const { return kind == Kind::Sym; }
    bool isSym(const std::string& s) const { return kind == Kind::Sym && name == s; }
    bool isAdd() const { return kind == Kind::Add; }
    bool isMul() const { return kind == Kind::Mul; }
    bool isPow() const { return kind == Kind::Pow; }
    bool isFunc() const { return kind == Kind::Func; }
    bool isFunc(const std::string& s) const { return kind == Kind::Func && name == s; }
    bool isZero() const { return isNum() && num.isZero(); }
    bool isOne() const { return isNum() && num.isOne(); }
    bool isMinusOne() const { return isNum() && num.n == -1 && num.d == 1; }
    bool isInt() const { return isNum() && num.isInt(); }
    Ex arg(size_t i) const { return args.at(i); }
};

// constructors (canonicalising)
Ex Num(long long v);
Ex Num(Rational r);
Ex Sym(const std::string& s);
Ex Add(const std::vector<Ex>& terms);
Ex Add(Ex a, Ex b);
inline Ex Add(Ex a, Ex b, Ex c) { return Add(std::vector<Ex>{a, b, c}); }
Ex Mul(const std::vector<Ex>& factors);
Ex Mul(Ex a, Ex b);
inline Ex Mul(Ex a, Ex b, Ex c) { return Mul(std::vector<Ex>{a, b, c}); }
inline Ex Mul(Ex a, Ex b, Ex c, Ex d) { return Mul(std::vector<Ex>{a, b, c, d}); }
Ex Pow(Ex base, Ex exp);
Ex Fn(const std::string& name, const std::vector<Ex>& args);
Ex Sqrt(Ex a);
Ex Int(long long v); // integer literal

// helpers
bool equals(const Ex& a, const Ex& b);
size_t hashOf(const Ex& a);
int compareExpr(const Ex& a, const Ex& b);
bool dependsOn(const Ex& a, const std::string& var);
bool dependsOnAny(const Ex& a, const std::vector<std::string>& vars);
void collectSymbols(const Ex& a, std::vector<std::string>& out);
bool isConstWrt(const Ex& a, const std::string& var);

// structural transformations
Ex substitute(const Ex& a, const std::string& var, const Ex& rep);
Ex substituteSubexpr(const Ex& a, const Ex& target, const Ex& rep);
Ex substituteMany(const Ex& a, const std::map<std::string, Ex>& m);
Ex diff(const Ex& a, const std::string& var);
Ex simplify(const Ex& a);   // canonical + light cleanup, idempotent
// Multi-step simplification: adds quotient laws, polynomial expansion and a
// real polynomial GCD on top of simplify(), and keeps the shortest form.
Ex simplifyStrong(const Ex& a);
// Expand logarithm identities ln(uv) = ln u + ln v and ln(u^k) = k ln u.
// Kept separate from simplifyStrong because the identity needs a positive
// branch assumption; explicit simplification actions opt in.
Ex expandLogIdentities(const Ex& a);
Ex expand(const Ex& a);
// Split z into a + b*i with a and b free of the imaginary unit.  Returns
// false when z is not a rational/polynomial/exponential expression in i.
bool splitRealImag(const Ex& z, Ex& reOut, Ex& imOut);
Ex together(const Ex& a);   // combine sums of fractions over one denominator
Ex cancelCommon(const Ex& a);
Ex factorOut(const Ex& a, const Ex& g);

// integration (exact; may contain an Integral node when no closed form is found)
Ex integrate(const Ex& f, const std::string& var, bool* closed = nullptr,
             std::string* method = nullptr);
bool hasUnevaluatedIntegral(const Ex& a);
bool polyCoeffs(const Ex& a, const std::string& var, std::vector<Ex>& coeffs);

// reasoning
Ex solveLinear(const Ex& a, const std::string& var); // solve a=0 if linear in var
std::vector<Ex> solvePoly(const Ex& a, const std::string& var, int maxDeg = 4); // rational/quadratic roots
// Exact real roots of a x^2 + b x + c = 0 in canonical simplest form:
// square factors are pulled out of the discriminant and common factors are
// cancelled, so x^2 - x - 1 yields (1 + sqrt(5))/2 rather than
// 1/2*(sqrt(5) + 1).
std::vector<Ex> solveQuadraticExact(const Rational& a, const Rational& b,
                                    const Rational& c);
Ex limitAt(const Ex& a, const std::string& var, const Ex& point);

// Function-name tests shared by the parser and the validators.
bool isKnownFunctionName(const std::string& name);
// First unknown function name in the tree, or an empty string when all names
// are known.  Used to turn "could not evaluate" into a precise message.
std::string unknownFunction(const Ex& a);

// printing
std::string toPlain(const Ex& a);
std::string toPretty(const Ex& a);
std::string toLatex(const Ex& a);
std::string toText(const Ex& a); // pretty with ascii fallback

// Convert a hand-written plain-notation formula (the strings stored inside
// `Sym("...")` by the curriculum engine) into LaTeX, and decide whether a
// free-form result line is a formula rather than prose.
std::string toLatexText(const std::string& text);
bool isMathText(const std::string& text);
// Variants that also accept a short prose label followed by a formula, e.g.
// "equation: -y'' + q y = f".
bool isMathLine(const std::string& text);
std::string toLatexLine(const std::string& text);
// Greek symbol helpers used by the printer.  Return an empty string when the
// name is not a Greek letter.
std::string greekSymbolLatex(const std::string& name);
std::string greekSymbolUnicode(const std::string& name);
std::string greekTextToUnicode(const std::string& text);

// parsing
Ex parseExpr(const std::string& s);
// parse an equation; returns lhs-rhs
Ex parseEquation(const std::string& s, std::string* lhsOut = nullptr, std::string* rhsOut = nullptr);
// derivative-aware parse (y', y'', dy/dx); independent variable
Ex parseODEExpr(const std::string& s, const std::string& indep = "x", std::string* depOut = nullptr,
                const std::vector<std::string>& implicitVars = {});
// ODE-specific parse that folds very long decimal literals to nearby bounded
// rationals before eager coefficient folding, avoiding overflow while retaining
// far more precision than the benchmark tolerances.
Ex parseODEExprCompact(const std::string& s, const std::string& indep = "x",
                       std::string* depOut = nullptr,
                       const std::vector<std::string>& implicitVars = {});

// derivative node helpers
bool isDeriv(const Ex& a);
Ex Deriv(const Ex& f, const std::string& x, int order);
Ex makeDeriv(const Ex& f, const std::string& x, int order); // canonical, folds order 0
int derivOrder(const Ex& a);

// misc
std::string trim(const std::string& s);
std::string replaceAll(std::string s, const std::string& from, const std::string& to);

} // namespace ode
