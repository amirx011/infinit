// infinit — exact and certified probability & statistics.
// SPDX-License-Identifier: Apache-2.0
#include "infinit/probability.hpp"

#include "infinit/discrete.hpp"
#include "analysis/special_functions/special_functions.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <utility>

namespace infinit {
namespace probability {

namespace {

using ode::Rational;
bool validProbability(const Rational& p) {
    return !p.isNeg() && p.n <= p.d;
}

Rational rationalPow(Rational base, long long exponent) {
    if (exponent < 0) return rationalPow(base.inv(), -exponent);
    Rational result(1);
    while (exponent > 0) {
        if (exponent & 1) result = result * base;
        exponent >>= 1;
        if (exponent) base = base * base;
    }
    return result;
}

Rational ipow(const Rational& base, long long exponent) {
    return rationalPow(base, exponent);
}

bool binomialCoefficient(long long n, long long k, long long* out) {
    return discrete::safeBinomial(n, k, out);
}

} // namespace

// ---------------------------------------------------------------- conditioning

bool totalProbability(const std::vector<Rational>& priors,
                      const std::vector<Rational>& conditionals,
                      Rational* out) {
    try {
        if (!out || priors.empty() || priors.size() != conditionals.size()) return false;
        Rational sum(0), priorSum(0);
        for (std::size_t i = 0; i < priors.size(); ++i) {
            if (!validProbability(priors[i]) || !validProbability(conditionals[i]))
                return false;
            sum = sum + priors[i] * conditionals[i];
            priorSum = priorSum + priors[i];
        }
        if (!priorSum.isOne()) return false;
        *out = sum;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool bayesPosterior(const std::vector<Rational>& priors,
                    const std::vector<Rational>& likelihoods,
                    std::vector<Rational>* posterior) {
    try {
        if (!posterior) return false;
        // A refused computation must not leave an earlier posterior behind.
        posterior->clear();
        if (priors.empty() || priors.size() != likelihoods.size()) return false;
        Rational evidence(0), priorSum(0);
        for (std::size_t i = 0; i < priors.size(); ++i) {
            if (!validProbability(priors[i]) || !validProbability(likelihoods[i]))
                return false;
            evidence = evidence + priors[i] * likelihoods[i];
            priorSum = priorSum + priors[i];
        }
        if (!priorSum.isOne() || evidence.isZero()) return false;
        posterior->assign(priors.size(), Rational(0));
        for (std::size_t i = 0; i < priors.size(); ++i)
            (*posterior)[i] = priors[i] * likelihoods[i] / evidence;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool independent(const Rational& p_a, const Rational& p_b,
                 const Rational& p_ab, bool* out) {
    try {
        if (!out || !validProbability(p_a) || !validProbability(p_b) ||
            !validProbability(p_ab))
            return false;
        *out = (p_a * p_b == p_ab);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

// ---------------------------------------------------------------- discrete PMF

bool binomialPmf(int n, int k, const Rational& p, Rational* out) {
    try {
        if (!out || n < 0 || k < 0 || k > n || !validProbability(p)) return false;
        long long choose = 0;
        if (!binomialCoefficient(n, k, &choose)) return false;
        const Rational term = Rational(choose) * ipow(p, k) *
                              ipow(Rational(1) - p, n - k);
        *out = term;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool binomialCdf(int n, int k, const Rational& p, Rational* out) {
    try {
        if (!out || n < 0 || !validProbability(p)) return false;
        if (k < 0) {
            *out = Rational(0);
            return true;
        }
        if (k > n) k = n;
        Rational sum(0);
        for (int i = 0; i <= k; ++i) {
            Rational term;
            if (!binomialPmf(n, i, p, &term)) return false;
            sum = sum + term;
        }
        *out = sum;
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool geometricPmf(int k, const Rational& p, Rational* out) {
    try {
        if (!out || k < 1 || !validProbability(p) || p.isZero()) return false;
        *out = p * ipow(Rational(1) - p, k - 1);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool geometricCdf(int k, const Rational& p, Rational* out) {
    try {
        if (!out || k < 1 || !validProbability(p) || p.isZero()) return false;
        *out = Rational(1) - ipow(Rational(1) - p, k);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool negativeBinomialPmf(int failures, int successes, const Rational& p,
                         Rational* out) {
    try {
        if (!out || failures < 0 || successes < 1 || !validProbability(p))
            return false;
        long long choose = 0;
        if (!binomialCoefficient(failures + successes - 1, failures, &choose))
            return false;
        *out = Rational(choose) * ipow(p, successes) *
               ipow(Rational(1) - p, failures);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

bool hypergeometricPmf(int population, int successes, int draws,
                       int observed, Rational* out) {
    try {
        if (!out || population < 0 || successes < 0 || draws < 0 || observed < 0 ||
            successes > population || draws > population || observed > successes ||
            draws - observed > population - successes)
            return false;
        long long a = 0, b = 0, total = 0;
        if (!binomialCoefficient(successes, observed, &a) ||
            !binomialCoefficient(population - successes, draws - observed, &b) ||
            !binomialCoefficient(population, draws, &total) || total == 0)
            return false;
        *out = Rational(a) * Rational(b) / Rational(total);
        return true;

    } catch (const std::exception&) {
        // Exact arithmetic is int64: a value that cannot be represented is
        // reported as unavailable instead of throwing across the C ABI.
        return false;
    }
}

// ---------------------------------------------------------------- moments

namespace {

MomentSummary rationalMoments(const Rational& mean, const Rational& variance,
                              double skewness, double excessKurtosis) {
    MomentSummary out;
    out.ok = true;
    out.exact = true;
    out.meanExact = mean;
    out.varianceExact = variance;
    out.mean = mean.toDouble();
    out.variance = variance.toDouble();
    out.skewness = skewness;
    out.excessKurtosis = excessKurtosis;
    return out;
}

} // namespace

MomentSummary binomialMoments(int n, const Rational& p) {
    if (n < 0 || !validProbability(p)) return {};
    const Rational mean = Rational(n) * p;
    const Rational variance = Rational(n) * p * (Rational(1) - p);
    const double meanD = mean.toDouble();
    const double varianceD = variance.toDouble();
    double skewness = 0.0, kurtosis = 0.0;
    if (varianceD > 0.0) {
        const double q = 1.0 - p.toDouble();
        skewness = (q - p.toDouble()) / std::sqrt(varianceD);
        kurtosis = (1.0 - 6.0 * p.toDouble() * q) / varianceD;
    }
    (void)meanD;
    return rationalMoments(mean, variance, skewness, kurtosis);
}

MomentSummary geometricMoments(const Rational& p) {
    if (!validProbability(p) || p.isZero()) return {};
    const Rational q = Rational(1) - p;
    const Rational mean = Rational(1) / p;
    const Rational variance = q / (p * p);
    const double pD = p.toDouble();
    const double qD = q.toDouble();
    double skewness = 0.0, kurtosis = 0.0;
    if (qD > 0.0) {
        skewness = (2.0 - pD) / std::sqrt(qD);
        kurtosis = 6.0 + pD * pD / qD;
    }
    return rationalMoments(mean, variance, skewness, kurtosis);
}

MomentSummary negativeBinomialMoments(int successes, const Rational& p) {
    if (successes < 1 || !validProbability(p) || p.isZero()) return {};
    const Rational q = Rational(1) - p;
    const Rational mean = Rational(successes) * q / p;
    const Rational variance = Rational(successes) * q / (p * p);
    const double pD = p.toDouble();
    const double qD = q.toDouble();
    const double r = static_cast<double>(successes);
    double skewness = 0.0, kurtosis = 0.0;
    if (qD > 0.0) {
        skewness = (2.0 - pD) / std::sqrt(r * qD);
        kurtosis = 6.0 / r + pD * pD / (r * qD);
    }
    return rationalMoments(mean, variance, skewness, kurtosis);
}

MomentSummary poissonMoments(double lambda) {
    if (!(lambda > 0.0) || !std::isfinite(lambda)) return {};
    MomentSummary out;
    out.ok = true;
    out.mean = lambda;
    out.variance = lambda;
    out.skewness = 1.0 / std::sqrt(lambda);
    out.excessKurtosis = 1.0 / lambda;
    return out;
}

MomentSummary normalMoments(double mean, double sd) {
    if (!(sd > 0.0) || !std::isfinite(mean) || !std::isfinite(sd)) return {};
    MomentSummary out;
    out.ok = true;
    out.mean = mean;
    out.variance = sd * sd;
    return out;
}

MomentSummary exponentialMoments(double rate) {
    if (!(rate > 0.0) || !std::isfinite(rate)) return {};
    MomentSummary out;
    out.ok = true;
    out.mean = 1.0 / rate;
    out.variance = 1.0 / (rate * rate);
    out.skewness = 2.0;
    out.excessKurtosis = 6.0;
    return out;
}

// ---------------------------------------------------------------- symbolic

ode::Ex jacobianDeterminant(const std::vector<ode::Ex>& functions,
                            const std::vector<std::string>& variables) {
    const std::size_t n = functions.size();
    if (n == 0 || variables.size() != n || n > 6) return nullptr;
    std::vector<std::vector<ode::Ex>> jacobian(
        n, std::vector<ode::Ex>(n, nullptr));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j)
            jacobian[i][j] = ode::diff(functions[i], variables[j]);

    std::function<ode::Ex(std::vector<std::vector<ode::Ex>>)> determinant =
        [&](std::vector<std::vector<ode::Ex>> matrix) -> ode::Ex {
        const std::size_t size = matrix.size();
        if (size == 1) return matrix[0][0];
        if (size == 2)
            return ode::Add(ode::Mul(matrix[0][0], matrix[1][1]),
                            ode::Mul(ode::Num(-1), ode::Mul(matrix[0][1], matrix[1][0])));
        ode::Ex sum = ode::Num(0);
        for (std::size_t col = 0; col < size; ++col) {
            if (!matrix[0][col]) continue;
            std::vector<std::vector<ode::Ex>> minor(
                size - 1, std::vector<ode::Ex>(size - 1, nullptr));
            for (std::size_t i = 1; i < size; ++i) {
                std::size_t target = 0;
                for (std::size_t j = 0; j < size; ++j) {
                    if (j == col) continue;
                    minor[i - 1][target++] = matrix[i][j];
                }
            }
            ode::Ex term = ode::Mul(matrix[0][col], determinant(minor));
            if (col % 2 == 1) term = ode::Mul(ode::Num(-1), term);
            sum = ode::Add(sum, term);
        }
        return sum;
    };
    return ode::simplify(determinant(std::move(jacobian)));
}

ode::Ex mgfFromPmf(const std::vector<Rational>& values,
                   const std::vector<Rational>& probabilities) {
    if (values.empty() || values.size() != probabilities.size()) return nullptr;
    Rational total(0);
    for (const Rational& p : probabilities) {
        if (!validProbability(p)) return nullptr;
        total = total + p;
    }
    // A moment generating function only exists for a probability mass
    // function; unnormalised weights would silently return the MGF of a
    // different law.
    if (!total.isOne()) return nullptr;
    const ode::Ex t = ode::Sym("t");
    std::vector<ode::Ex> terms;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (probabilities[i].isZero()) continue;
        terms.push_back(ode::Mul(ode::Num(probabilities[i]),
                                 ode::Fn("exp", {ode::Mul(t, ode::Num(values[i]))})));
    }
    return terms.empty() ? ode::Num(0) : ode::simplify(ode::Add(terms));
}

ode::Ex binomialMgf(int n, const Rational& p) {
    if (n < 0 || !validProbability(p)) return nullptr;
    // A large exponent makes the symbolic power unrepresentable; the exact
    // MGF is then unavailable rather than thrown at the caller.
    try {
        const ode::Ex t = ode::Sym("t");
        const ode::Ex base = ode::Add(ode::Num(Rational(1) - p),
                                      ode::Mul(ode::Num(p), ode::Fn("exp", {t})));
        return ode::simplify(ode::Pow(base, ode::Num(n)));
    } catch (const std::exception&) {
        return nullptr;
    }
}

} // namespace probability
} // namespace infinit
