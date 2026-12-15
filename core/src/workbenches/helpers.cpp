// Infinit Lab — calculus workbench topics: helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

// Zero-snapping threshold for this workbench; the formatter itself lives in
// topic_common.hpp so the rule is stated once.
std::string numStr(double v, int digits) {
    return formatNumber(v, digits, 1e-10);
}

// Like numStr, but never rounds a small positive value down to zero.  Used
// for quantities whose sign is part of the answer (populations, drift).
std::string rawNumStr(double v, int digits) {
    if (std::isnan(v)) return "nan";
    if (!std::isfinite(v)) return v < 0 ? "-inf" : "inf";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*g", digits, v);
    std::string s(buf);
    if (s.find('.') != std::string::npos && s.find('e') == std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    return s;
}

// n·π/L as a symbolic multiple of π.  Keeping π symbolic avoids printing a
// huge rational approximation of π, and the usual L = π cancels to n exactly.
Ex piMultiple(int n, double L) {
    if (std::fabs(L - kPi) < 1e-9) return Num(n);
    return Mul(Num(n), Sym("pi"), Pow(numEx(L), Num(-1)));
}

// Keep a literal pi in coefficients instead of its long rational shadow.
Ex numOrPi(double v) {
    if (std::fabs(v - kPi) < 1e-9) return Sym("pi");
    return numEx(v);
}

// Display helper: keep simple exact fractions (1/2, 3/5, 19) and fall back to
// a short decimal for coefficients that would otherwise print as huge
// rationals (damped frequencies, RK4 values, ...).
Ex smartNum(double v) {
    if (!std::isfinite(v)) return nullptr;
    if (std::fabs(v) < 1e-12) return Num(0);
    const double rounded = std::round(v);
    // llround-style casts are undefined outside the int64 range; a value that
    // large falls through to fromDouble, which refuses it.
    if (std::fabs(rounded) < 9.0e18 && std::fabs(v - rounded) < 1e-10)
        return Num((long long)rounded);
    const Rational simple = Rational::fromDouble(v, 100);
    if (std::fabs(simple.toDouble() - v) < 1e-9) return Num(simple);
    return Fn("decimal", {Num(Rational::fromDouble(v))});
}

// Fourier coefficients of textbook functions are exact multiples of pi, pi^2 or
// their reciprocals, but Simpson integration only returns the decimal.  Recover
// the exact form so x^2 on [-pi, pi] ends with pi^2/3 instead of a fraction with
// a seven-digit denominator.
Ex exactCoeff(double v) {
    if (!std::isfinite(v)) return nullptr;
    if (std::fabs(v) < 1e-12) return Num(0);
    auto small = [](double r, long long* num, long long* den) {
        for (long long d = 1; d <= 1000; ++d) {
            const double scaled = r * (double)d;
            const double rounded = std::round(scaled);
            if (std::fabs(scaled - rounded) <= 5e-9 && std::fabs(rounded) <= 100000.0) {
                *num = (long long)std::llround(rounded);
                *den = d;
                return true;
            }
        }
        return false;
    };
    long long n = 0, d = 1;
    const double pi2 = kPi * kPi;
    if (small(v / pi2, &n, &d)) return Mul(Num(Rational(n, d)), Pow(Sym("pi"), Num(2)));
    if (small(v / kPi, &n, &d)) return Mul(Num(Rational(n, d)), Sym("pi"));
    if (small(v * pi2, &n, &d)) return Mul(Num(Rational(n, d)), Pow(Sym("pi"), Num(-2)));
    if (small(v * kPi, &n, &d)) return Mul(Num(Rational(n, d)), Pow(Sym("pi"), Num(-1)));
    if (small(v, &n, &d)) return Num(Rational(n, d));
    return smartNum(v);
}

Ex expEx(const Ex& a) { return Fn("exp", {a}); }

Ex sinEx(const Ex& a) { return Fn("sin", {a}); }

Ex cosEx(const Ex& a) { return Fn("cos", {a}); }

Ex sinhEx(const Ex& a) { return Fn("sinh", {a}); }

Ex coshEx(const Ex& a) { return Fn("cosh", {a}); }

double evalF(const Ex& f, const std::string& x, double xv, const std::string& y,
             double yv, bool* ok) {
    std::map<std::string, double> vars;
    vars[x] = xv;
    if (!y.empty()) vars[y] = yv;
    bool local = false;
    const double v = evalReal(f, vars, &local);
    if (ok) *ok = local;
    return local ? v : std::numeric_limits<double>::quiet_NaN();
}

void baseId(Result& r, const std::string& mode, const std::string& typeId,
            const std::string& variable) {
    r.ok = true;
    r.mode = mode;
    r.typeId = typeId;
    r.variable = variable;
    r.engine = "native";
    r.closedForm = true;
    r.verified = true;
}

void failFrom(Result& r, const std::exception& e, const char* where) {
    if (const auto* coded = dynamic_cast<const EngineError*>(&e)) {
        r.errorCode = coded->code;
        r.errorDetail = coded->detail;
    } else if (dynamic_cast<const OverflowError*>(&e)) {
        // Exact arithmetic is int64.  When a product leaves the range the
        // operation is refused, never wrapped, and the caller is told why.
        r.errorCode = "integer_overflow";
        r.errorDetail = e.what();
    } else {
        r.errorCode = "unavailable";
        r.errorDetail = std::string(where) + ": " + e.what();
    }
    r.ok = false;
    r.verified = false;
    r.error.clear();
}

void failDomain(Result& r, bool en, const DomainIssue& issue) {
    r.ok = false;
    r.verified = false;
    r.errorCode = issue.code.empty() ? "singular" : issue.code;
    r.errorDetail = issue.detail;
    r.errorPoint = issue.point;
    r.hasErrorPoint = true;
    r.error.clear();
}

bool validCoefficient(double v) {
    if (!std::isfinite(v)) return false;
    if (v >= (double)std::numeric_limits<long long>::max() ||
        v <= (double)std::numeric_limits<long long>::min())
        return false;
    return std::fabs(v) <= 1e10;
}

Ex linearCombine(double c1, const Ex& f1, double c2, const Ex& f2) {
    std::vector<Ex> terms;
    if (std::fabs(c1) > 1e-14) terms.push_back(Mul(numEx(c1), f1));
    if (std::fabs(c2) > 1e-14) terms.push_back(Mul(numEx(c2), f2));
    if (terms.empty()) return Num(0);
    return Add(terms);
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
