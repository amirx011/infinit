// Infinit Lab — probability workbenches: expectation implementation.
// SPDX-License-Identifier: Apache-2.0

#include "probability/engine/internal.hpp"

namespace infinit {
namespace probability {

using namespace detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

//
// A finite discrete law is a list of values with rational probabilities.  The
// moments are sums of rational terms, so they stay exact; the generating
// functions are built symbolically from the same table.
bool discreteLawSound(const std::vector<Rational>& values,
                      const std::vector<Rational>& probabilities) {
    if (values.empty() || values.size() != probabilities.size() ||
        values.size() > 64)
        return false;
    Rational total;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (probabilities[i].isNeg()) return false;
        // Two rows for the same value would be the same atom counted twice.
        for (std::size_t j = i + 1; j < values.size(); ++j)
            if (values[i].n == values[j].n && values[i].d == values[j].d)
                return false;
        total = total + probabilities[i];
    }
    return total.isOne();
}

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

bool analyzeDiscreteLaw(const std::vector<Rational>& values,
                        const std::vector<Rational>& probabilities,
                        DiscreteLawAnalysis* out, bool* overflow) {
    if (overflow) *overflow = false;
    if (!out) return false;
    try {
        if (!discreteLawSound(values, probabilities)) return false;
        Rational mean, second, third;
        for (std::size_t i = 0; i < values.size(); ++i) {
            const Rational& p = probabilities[i];
            const Rational& x = values[i];
            mean = mean + x * p;
            second = second + x * x * p;
            third = third + x * x * x * p;
        }
        DiscreteLawAnalysis analysis;
        analysis.mean = mean;
        analysis.secondMoment = second;
        analysis.thirdMoment = third;
        analysis.variance = second - mean * mean;
        *out = analysis;
        return true;
    } catch (const std::exception&) {
        // A product of large rationals can overflow int64; the caller gets a
        // refusal (tagged as overflow) instead of a wrapped moment.
        if (overflow) *overflow = true;
        return false;
    }
}

ode::Ex discreteMomentGeneratingFunction(
    const std::vector<Rational>& values,
    const std::vector<Rational>& probabilities) {
    if (!discreteLawSound(values, probabilities)) return nullptr;
    try {
        const ode::Ex t = ode::Sym("t");
        std::vector<ode::Ex> terms;
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (probabilities[i].isZero()) continue;
            terms.push_back(ode::Mul(
                ode::Num(probabilities[i]),
                ode::Fn("exp", {ode::Mul(t, ode::Num(values[i]))})));
        }
        if (terms.empty()) return ode::Num(0);
        return ode::simplify(ode::Add(terms));
    } catch (const std::exception&) {
        return nullptr;
    }
}

ode::Ex discreteCumulantGeneratingFunction(
    const std::vector<Rational>& values,
    const std::vector<Rational>& probabilities) {
    const ode::Ex mgf = discreteMomentGeneratingFunction(values, probabilities);
    if (!mgf) return nullptr;
    return ode::simplify(ode::Fn("ln", {mgf}));
}

} // namespace probability
} // namespace infinit
