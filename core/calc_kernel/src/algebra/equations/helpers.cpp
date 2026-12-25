// infinit — exact equation solver plugin: helpers implementation.
// SPDX-License-Identifier: Apache-2.0

#include "algebra/equations/internal.hpp"

#include <complex>

namespace calc_kernel {

using namespace solveset_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace solveset_detail {

// Numeric fallback.  Returns nothing when the expression is not a real finite
// number (complex branch, logarithm of a negative, division by zero, ...), so
// callers can reject a candidate instead of silently treating it as 0.
std::optional<double> tryApprox(const Ex& e) {
    if (!e) return std::nullopt;
    bool ok = false;
    try {
        const double v = ode::evalReal(e, {}, &ok);
        if (ok && std::isfinite(v)) return v;
    } catch (...) {}
    return std::nullopt;
}

// A notebook equation can still contain a derivative, e.g. `solve(f'(x) = 0)`
// after the session environment expands the prime.  The polynomial solver only
// understands the variable, so those nodes are differentiated exactly first.
// A body outside the exact calculus stays untouched for the plugin to report.
Ex evaluateDerivatives(const Ex& e, const std::string& var) {
    if (!e) return e;
    if (e->kind == ode::Kind::Func && e->name == "Deriv" &&
        e->args.size() == 3) {
        const std::string with =
            e->args[1]->isSym() ? e->args[1]->name : var;
        const int order = e->args[2]->isNum() ? int(e->args[2]->num.n) : 1;
        try {
            Ex body = evaluateDerivatives(e->args[0], with);
            for (int i = 0; i < (order < 1 ? 1 : order); ++i)
                body = ode::simplifyStrong(ode::diff(body, with));
            return body;
        } catch (...) {
            return e;
        }
    }
    if (e->kind == ode::Kind::Func &&
        (e->name == "diff" || e->name == "derivative" ||
         e->name == "differentiate")) {
        if (e->args.empty()) return e;
        std::string with = var;
        if (e->args.size() >= 2 && e->args[1]->isSym()) with = e->args[1]->name;
        try {
            return ode::simplifyStrong(
                ode::diff(evaluateDerivatives(e->args[0], with), with));
        } catch (...) {
            return e;
        }
    }
    if (e->args.empty()) return e;
    std::vector<Ex> args;
    args.reserve(e->args.size());
    bool changed = false;
    for (const auto& a : e->args) {
        Ex next = evaluateDerivatives(a, var);
        changed = changed || next != a;
        args.push_back(std::move(next));
    }
    if (!changed) return e;
    switch (e->kind) {
        case ode::Kind::Add: return ode::Add(args);
        case ode::Kind::Mul: return ode::Mul(args);
        case ode::Kind::Pow: return ode::Pow(args[0], args[1]);
        case ode::Kind::Func: return ode::Fn(e->name, args);
        default: return e;
    }
}

// Ordering key for root lists.  Values that cannot be evaluated numerically
// sort after every finite root; equality of the sentinel keeps the comparator
// a valid strict weak ordering (unlike NaN).
double approx(const Ex& e) {
    const auto v = tryApprox(e);
    if (v) return *v;
    if (!e) return std::numeric_limits<double>::infinity();
    bool ok = false;
    try {
        const std::complex<double> z = ode::evalComplex(e, {}, &ok);
        if (ok && std::isfinite(z.real()) && std::isfinite(z.imag()))
            return z.real();
    } catch (...) {}
    return std::numeric_limits<double>::infinity();
}

bool isZeroExact(const Ex& e) {
    if (!e) return false;
    try {
        Ex s = ode::simplifyStrong(ode::expand(e));
        return s && s->isZero();
    } catch (...) {
        return false;
    }
}

bool sameValue(const Ex& a, const Ex& b) {
    if (!a || !b) return a == b;
    if (a.get() == b.get()) return true;
    try {
        if (isZeroExact(ode::Add(a, ode::Mul(ode::Num(-1), b)))) return true;
    } catch (...) {
    }
    try {
        return ode::toPlain(a) == ode::toPlain(b);
    } catch (...) {
        return false;
    }
}

// Remove exact duplicates without relying on floating point: radicals and
// trigonometric closed forms often do not evaluate to a double.
void dedupeRoots(std::vector<Ex>& roots) {
    std::vector<Ex> unique;
    for (const auto& r : roots) {
        if (!r) continue;
        bool duplicate = false;
        for (const auto& u : unique) {
            if (sameValue(r, u)) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) unique.push_back(r);
    }
    roots.swap(unique);
}

bool verifiesAt(const Ex& expr, const std::string& var, const Ex& root) {
    Ex value = ode::simplifyStrong(ode::substitute(expr, var, root));
    if (isZeroExact(value)) return true;
    bool ok = false;
    double v = 0;
    try {
        v = ode::evalReal(value, {}, &ok);
    } catch (...) { ok = false; }
    if (!ok || !std::isfinite(v)) {
        // Complex candidates: verify with complex evaluation.
        bool cok = false;
        try {
            const std::complex<double> z = ode::evalComplex(value, {}, &cok);
            if (cok && std::isfinite(z.real()) && std::isfinite(z.imag())) {
                bool scaleOkC = false;
                double scaleC = 0.0;
                try {
                    Ex s = ode::substitute(ode::Add(ode::Num(1), ode::Pow(expr, ode::Num(2))),
                                           var, root);
                    const std::complex<double> zs = ode::evalComplex(s, {}, &scaleOkC);
                    if (scaleOkC) scaleC = std::abs(zs);
                } catch (...) { scaleOkC = false; }
                const double boundC = 1.0 + (scaleOkC && std::isfinite(scaleC) ? scaleC : 0.0);
                return std::abs(z) <= 1e-8 * boundC;
            }
        } catch (...) { cok = false; }
        return false;
    }
    bool scaleOk = false;
    double scale = 0;
    try {
        Ex s = ode::substitute(ode::Add(ode::Num(1), ode::Pow(expr, ode::Num(2))),
                               var, root);
        scale = ode::evalReal(s, {}, &scaleOk);
    } catch (...) {
        scaleOk = false;
    }
    double bound = 1.0 + (scaleOk && std::isfinite(scale) ? std::fabs(scale) : 0.0);
    return std::fabs(v) <= 1e-9 * bound;
}

std::string rationalText(const Rational& r) {
    return r.d == 1 ? std::to_string(r.n) : std::to_string(r.n) + "/" + std::to_string(r.d);
}

} // namespace solveset_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
