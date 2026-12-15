// Infinit Lab — discrete mathematics and probability workbenches: discrete_distributions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ---------------------------------------------------- discrete distributions

/// Numeric fallback for a PMF/CDF whose exact rational does not fit in int64.
/// The value is still the same probability, just no longer exact.
Result numericDistribution(Result& r, const std::string& label, double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.result_rounded_for_display");
    answerNumeric(r, value, label + " \\approx " + formatNumber(value, 10, 0.0));
    addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    return r;
}

bool parseBooleanText(const std::string& text, bool* out) {
    const std::string value = lowerCopy(trimCopy(text));
    if (value == "true" || value == "yes" || value == "1") {
        *out = true;
        return true;
    }
    if (value == "false" || value == "no" || value == "0") {
        *out = false;
        return true;
    }
    return false;
}

/// Normal approximation of a lattice CDF with an optional continuity
/// correction.  `upper` evaluates P(X >= k), whose boundary is k - 1/2.
Result normalApproximation(Result& r, const TopicRequest& req, double mean,
                           double sd, long long k) {
    if (!(sd > 0.0) || !std::isfinite(mean) || !std::isfinite(sd))
        return codedFailure("bad_arguments");
    bool correction = true;
    if (!parseBooleanText(req.text("correction", "true"), &correction))
        return codedFailure("bad_arguments");
    const std::string tail = lowerCopy(req.text("tail", "lower"));
    if (tail != "lower" && tail != "upper")
        return codedFailure("bad_arguments");
    const double boundary =
        static_cast<double>(k) + (correction ? (tail == "upper" ? -0.5 : 0.5) : 0.0);
    const double z = (boundary - mean) / sd;
    const double value = tail == "upper"
                             ? 1.0 - infinit::probability::normalCdf(z)
                             : infinit::probability::normalCdf(z);
    const std::string label =
        std::string(tail == "upper" ? "P(X \\ge " : "P(X \\le ") +
        std::to_string(k) + ") \\approx \\Phi(" +
        formatNumber(z, 6, 0.0) + ")" +
        (correction ? " with continuity correction" : " without correction");
    return numericDistribution(r, label, value);
}

// Log-space helpers: exact rationals stop fitting in int64 once n or k grows,
// but the probability itself is still well defined.
double logChooseD(int n, int k) {
    if (k < 0 || k > n) return -std::numeric_limits<double>::infinity();
    return std::lgamma(static_cast<double>(n) + 1.0) -
           std::lgamma(static_cast<double>(k) + 1.0) -
           std::lgamma(static_cast<double>(n - k) + 1.0);
}

double binomialPmfNumeric(int n, int k, double p) {
    if (p <= 0.0) return k == 0 ? 1.0 : 0.0;
    if (p >= 1.0) return k == n ? 1.0 : 0.0;
    return std::exp(logChooseD(n, k) +
                    static_cast<double>(k) * std::log(p) +
                    static_cast<double>(n - k) * std::log1p(-p));
}

double geometricPmfNumeric(int k, double p) {
    if (k < 1 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return k == 1 ? 1.0 : 0.0;
    // exp(log p + (k-1) log(1-p)) keeps a far tail finite where pow() would
    // underflow to zero.
    return std::exp(std::log(p) + static_cast<double>(k - 1) * std::log1p(-p));
}

double geometricCdfNumeric(int k, double p) {
    if (k < 1 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return 1.0;
    // 1 - (1-p)^k through expm1: for small p and k the subtraction would lose
    // every significant digit.
    return -std::expm1(static_cast<double>(k) * std::log1p(-p));
}

double negativeBinomialPmfNumeric(int failures, int successes, double p) {
    if (failures < 0 || successes <= 0 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return failures == 0 ? 1.0 : 0.0;
    // Evaluate in log space: exp(logChoose) can overflow while the outcome is
    // still a perfectly ordinary probability, and inf * 0 becomes NaN.
    const double logValue =
        logChooseD(failures + successes - 1, failures) +
        static_cast<double>(successes) * std::log(p) +
        static_cast<double>(failures) * std::log1p(-p);
    return std::exp(logValue);
}

double hypergeometricPmfNumeric(int population, int successes, int draws,
                                int observed) {
    return std::exp(logChooseD(successes, observed) +
                    logChooseD(population - successes, draws - observed) -
                    logChooseD(population, draws));
}

/// Exact finite sum of rational PMF terms.  The term cap keeps a tail from
/// stalling the request; the rational denominators overflow long before a
/// thousand terms anyway, so the caller falls back to the numeric CDF.
bool exactNegativeBinomialCdf(int failures, int successes, const Rational& p,
                              Rational* out) {
    if (failures < 0 || successes < 1) return false;
    // With p = 0 a success never arrives, so every finite CDF value is zero
    // even when the term cap would otherwise refuse the sum.
    if (p.n == 0) {
        *out = Rational(0);
        return true;
    }
    if (failures > 512) return false;
    try {
        Rational sum(0);
        for (int i = 0; i <= failures; ++i) {
            Rational term;
            if (!infinit::probability::negativeBinomialPmf(i, successes, p,
                                                           &term)) {
                return false;
            }
            sum = sum + term;
        }
        *out = sum;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool exactHypergeometricCdf(int population, int successes, int draws,
                            int observed, Rational* out) {
    const int low = std::max(0, draws - (population - successes));
    const int high = std::min(successes, draws);
    if (observed < low) {
        *out = Rational(0);
        return true;
    }
    const int upper = std::min(observed, high);
    if (upper - low > 512) return false;
    try {
        Rational sum(0);
        for (int i = low; i <= upper; ++i) {
            Rational term;
            if (!infinit::probability::hypergeometricPmf(population, successes,
                                                         draws, i, &term)) {
                return false;
            }
            sum = sum + term;
        }
        *out = sum;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

/// Shared scaffolding for an exact PMF/CDF answer.
Result exactDistribution(Result& r, const std::string& label,
                         const Rational& value) {
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.exact_rational_arithmetic");
    answerExact(r, value, label + " = " + toLatex(Num(value)));
    addCheck(r, "check.probability_is_valid",
             !(value < Rational(0)) && !(Rational(1) < value));
    return r;
}

/// A mean or variance is a scalar like a probability, but it is not bounded by
/// one; the definition check replaces the probability check.
Result exactMoment(Result& r, const std::string& label, const Rational& value) {
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.exact_rational_arithmetic");
    answerExact(r, value, label + " = " + toLatex(Num(value)));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result numericMoment(Result& r, const std::string& label, double value) {
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.result_rounded_for_display");
    answerNumeric(r, value, label + " \\approx " + formatNumber(value, 10, 0.0));
    addCheck(r, "check.definition_applies", value >= 0.0);
    return r;
}

Result binomialTopic(const TopicRequest& req) {
    Result r = baseResult("prob_binomial");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 10, &n) || !intParam(req, "k", 5, &k)) {
        return codedFailure("bad_arguments");
    }
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || n > 1000000) return codedFailure("bad_arguments");
    const double pd = p.toDouble();
    if (!(pd >= 0.0 && pd <= 1.0)) return codedFailure("bad_arguments");
    const std::string kind = lowerCopy(req.text("kind", "pmf"));

    if (kind == "mean") {
        return exactMoment(r, "E[X] = n p", Rational(n) * p);
    }
    if (kind == "variance") {
        return exactMoment(r, "Var(X) = n p (1-p)",
                           Rational(n) * p * (Rational(1) - p));
    }
    if (kind == "normal_approx") {
        if (k < 0 || k > n) return codedFailure("bad_arguments");
        return normalApproximation(
            r, req, static_cast<double>(n) * pd,
            std::sqrt(static_cast<double>(n) * pd * (1.0 - pd)), k);
    }
    const bool cdf = kind == "cdf";
    const bool survival = kind == "survival";
    if (!cdf && !survival && kind != "pmf") return codedFailure("bad_arguments");
    if (k < 0 || k > n) return codedFailure("bad_arguments");

    Rational value;
    // Exact rationals stop fitting long before n does; above 200 trials the
    // numeric path is the only meaningful one, and it is evaluated in log
    // space so n = 10^6 still answers.
    const bool exact =
        n <= 200 &&
        (cdf || survival
             ? infinit::probability::binomialCdf(
                   static_cast<int>(n), static_cast<int>(k), p, &value)
             : infinit::probability::binomialPmf(
                   static_cast<int>(n), static_cast<int>(k), p, &value));
    const std::string label =
        std::string(survival ? "P(X > " : cdf ? "P(X \\le " : "P(X = ") +
        std::to_string(k) + ")";
    if (!exact) {
        double numeric = 0.0;
        if (survival) {
            numeric = k >= n ? 0.0
                             : infinit::probability::regularizedIncompleteBeta(
                                   pd, static_cast<double>(k + 1),
                                   static_cast<double>(n - k));
        } else {
            numeric = cdf ? infinit::probability::binomialCdfNumeric(
                                static_cast<int>(n), static_cast<int>(k), pd)
                          : binomialPmfNumeric(static_cast<int>(n),
                                               static_cast<int>(k), pd);
        }
        return numericDistribution(r, label, numeric);
    }
    return exactDistribution(r, label,
                             survival ? Rational(1) - value : value);
}

Result geometricTopic(const TopicRequest& req) {
    Result r = baseResult("prob_geometric");
    long long k = 0;
    if (!intParam(req, "k", 5, &k)) return codedFailure("bad_arguments");
    Rational p;
    if (!parseRationalToken(req.text("p", "1/3"), &p)) {
        return codedFailure("bad_arguments");
    }
    const double pd = p.toDouble();
    if (!(pd > 0.0 && pd <= 1.0)) return codedFailure("bad_arguments");
    const std::string kind = lowerCopy(req.text("kind", "pmf"));
    if (kind == "mean") {
        return exactMoment(r, "E[X] = 1/p", Rational(1) / p);
    }
    if (kind == "variance") {
        return exactMoment(r, "Var(X) = (1-p)/p^2",
                           (Rational(1) - p) / (p * p));
    }
    const bool cdf = kind == "cdf";
    const bool survival = kind == "survival";
    if ((!cdf && !survival && kind != "pmf") || k < 1 || k > 200000)
        return codedFailure("bad_arguments");

    Rational value;
    const bool ok =
        cdf || survival
            ? infinit::probability::geometricCdf(static_cast<int>(k), p, &value)
            : infinit::probability::geometricPmf(static_cast<int>(k), p, &value);
    const std::string label =
        std::string(survival ? "P(X > " : cdf ? "P(X \\le " : "P(X = ") +
        std::to_string(k) + ")";
    if (!ok) {
        const double numeric =
            survival
                ? std::pow(1.0 - pd, static_cast<double>(k))
                : (cdf ? geometricCdfNumeric(static_cast<int>(k), pd)
                       : geometricPmfNumeric(static_cast<int>(k), pd));
        return numericDistribution(r, label, numeric);
    }
    return exactDistribution(r, label,
                             survival ? Rational(1) - value : value);
}

Result negativeBinomialTopic(const TopicRequest& req) {
    Result r = baseResult("prob_negbinom");
    long long failures = 0, successes = 0;
    if (!intParam(req, "failures", 4, &failures) ||
        !intParam(req, "successes", 2, &successes)) {
        return codedFailure("bad_arguments");
    }
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (failures < 0 || successes < 1 || failures > 200000 ||
        successes > 1000000) {
        return codedFailure("bad_arguments");
    }
    const double pd = p.toDouble();
    if (!(pd >= 0.0 && pd <= 1.0)) return codedFailure("bad_arguments");
    const std::string kind = lowerCopy(req.text("kind", "pmf"));
    if (kind == "mean") {
        if (pd <= 0.0) return codedFailure("bad_arguments");
        return exactMoment(r, "E[X] = r (1-p)/p",
                           Rational(successes) * (Rational(1) - p) / p);
    }
    if (kind == "variance") {
        if (pd <= 0.0) return codedFailure("bad_arguments");
        return exactMoment(r, "Var(X) = r (1-p)/p^2",
                           Rational(successes) * (Rational(1) - p) / (p * p));
    }
    const bool cdf = kind == "cdf";
    const bool survival = kind == "survival";
    if (!cdf && !survival && kind != "pmf") return codedFailure("bad_arguments");

    Rational value;
    const std::string label =
        std::string((survival ? "P(X > " : cdf ? "P(X \\le " : "P(X = ")) +
        std::to_string(failures) + ")";
    if (cdf || survival) {
        // The CDF is a finite sum of rational PMF terms, so it stays exact
        // while the denominator fits; only a long or overflowing tail falls
        // back to the incomplete beta.
        if (exactNegativeBinomialCdf(static_cast<int>(failures),
                                     static_cast<int>(successes), p, &value)) {
            return exactDistribution(r, label,
                                     survival ? Rational(1) - value : value);
        }
        if (pd <= 0.0) return codedFailure("bad_arguments");
        if (survival) {
            const double numeric =
                pd >= 1.0
                    ? 0.0
                    : infinit::probability::regularizedIncompleteBeta(
                          1.0 - pd, static_cast<double>(failures + 1),
                          static_cast<double>(successes));
            return numericDistribution(r, label, numeric);
        }
        return numericDistribution(
            r, label,
            infinit::probability::negativeBinomialCdfNumeric(
                static_cast<int>(failures), static_cast<int>(successes), pd));
    }
    if (!infinit::probability::negativeBinomialPmf(
            static_cast<int>(failures), static_cast<int>(successes), p, &value)) {
        if (pd <= 0.0) return codedFailure("bad_arguments");
        return numericDistribution(
            r, label,
            negativeBinomialPmfNumeric(static_cast<int>(failures),
                                       static_cast<int>(successes), pd));
    }
    return exactDistribution(r, label, value);
}

Result hypergeometricTopic(const TopicRequest& req) {
    Result r = baseResult("prob_hypergeometric");
    long long population = 0, successes = 0, draws = 0, k = 0;
    if (!intParam(req, "population", 50, &population) ||
        !intParam(req, "successes", 10, &successes) ||
        !intParam(req, "draws", 5, &draws) || !intParam(req, "k", 2, &k)) {
        return codedFailure("bad_arguments");
    }
    if (population < 0 || successes < 0 || draws < 0 ||
        successes > population || draws > population) {
        return codedFailure("bad_arguments");
    }
    // Counts beyond this leave both the exact coefficients and the int-based
    // numeric fallback meaningless, so they are refused up front.
    if (population > 1000000) return codedFailure("number_too_large");
    const std::string kind = lowerCopy(req.text("kind", "pmf"));
    if (kind == "mean" || kind == "variance") {
        if (population == 0)
            return exactMoment(r, kind == "mean" ? "E[X] = n K/N"
                                                 : "Var(X) = 0",
                               Rational(0));
        const Rational share = Rational(successes) / Rational(population);
        if (kind == "mean")
            return exactMoment(r, "E[X] = n K/N", Rational(draws) * share);
        Rational variance = Rational(draws) * share * (Rational(1) - share);
        if (population > 1)
            variance = variance *
                       Rational(population - draws, population - 1);
        return exactMoment(
            r, "Var(X) = n (K/N)(1-K/N)(N-n)/(N-1)", variance);
    }
    const bool cdf = kind == "cdf";
    const bool survival = kind == "survival";
    if (!cdf && !survival && kind != "pmf") return codedFailure("bad_arguments");
    if (k < 0 || k > draws || k > successes) return codedFailure("bad_arguments");

    Rational value;
    const std::string label =
        std::string((survival ? "P(X > " : cdf ? "P(X \\le " : "P(X = ")) +
        std::to_string(k) + ")";
    if (cdf || survival) {
        // The support is finite, so the CDF is an exact rational sum until its
        // denominator overflows; the log-space recurrence covers the rest.
        if (exactHypergeometricCdf(static_cast<int>(population),
                                   static_cast<int>(successes),
                                   static_cast<int>(draws), static_cast<int>(k),
                                   &value)) {
            return exactDistribution(r, label,
                                     survival ? Rational(1) - value : value);
        }
        double numeric = infinit::probability::hypergeometricCdfNumeric(
            static_cast<int>(population), static_cast<int>(successes),
            static_cast<int>(draws), static_cast<int>(k));
        if (survival) numeric = std::max(0.0, std::min(1.0, 1.0 - numeric));
        return numericDistribution(r, label, numeric);
    }
    if (!infinit::probability::hypergeometricPmf(
            static_cast<int>(population), static_cast<int>(successes),
            static_cast<int>(draws), static_cast<int>(k), &value)) {
        return numericDistribution(
            r, label,
            hypergeometricPmfNumeric(static_cast<int>(population),
                                     static_cast<int>(successes),
                                     static_cast<int>(draws),
                                     static_cast<int>(k)));
    }
    return exactDistribution(r, label, value);
}

Result poissonTopic(const TopicRequest& req) {
    Result r = baseResult("prob_poisson");
    long long k = 0;
    if (!intParam(req, "k", 3, &k)) return codedFailure("bad_arguments");
    const double lambda = req.number("lambda", 2.5);
    if (!(lambda > 0.0) || !std::isfinite(lambda)) {
        return codedFailure("bad_arguments");
    }
    const std::string kind = lowerCopy(req.text("kind", "pmf"));
    if (kind == "mean") return numericMoment(r, "E[X] = lambda", lambda);
    if (kind == "variance") return numericMoment(r, "Var(X) = lambda", lambda);
    if (kind == "normal_approx") {
        return normalApproximation(r, req, lambda, std::sqrt(lambda), k);
    }
    const bool cdf = kind == "cdf";
    const bool survival = kind == "survival";
    if ((!cdf && !survival && kind != "pmf") || k < 0 || k > 1000000)
        return codedFailure("bad_arguments");
    const double value =
        survival
            ? infinit::probability::regularizedIncompleteGamma(
                  static_cast<double>(k + 1), lambda)
            : (cdf ? infinit::probability::poissonCdf(static_cast<int>(k),
                                                      lambda)
                   : infinit::probability::poissonPmf(static_cast<int>(k),
                                                      lambda));
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    addStep(r, "step.title.apply_the_formula",
            Sym(survival ? "P(X > k) = sum_{j=k+1} exp(-lambda) lambda^j / j!"
                         : cdf ? "P(X <= k) = sum_{j=0}^k exp(-lambda) lambda^j / j!"
                               : "P(X = k) = exp(-lambda) lambda^k / k!"),
            "step.note.no_elementary_closed_form");
    answerNumeric(r, value,
                  std::string((survival ? "P(X > " : cdf ? "P(X \\le "
                                                           : "P(X = ")) +
                      std::to_string(k) + ") \\approx " +
                      formatNumber(value, 10, 0.0));
    addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
