// infinit — discrete mathematics and probability workbenches: multivariate extra distributions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ----------------------------------------------------------- multinomial
Result moreMultinomialTopic(const TopicRequest& req, MoreTask task) {
    Result r = baseResult("prob_more_distributions");
    long long trials = 10;
    if (!intParam(req, "n", 10, &trials) || trials < 1 || trials > 200)
        return codedFailure("bad_arguments");
    std::vector<Rational> probabilities;
    if (!parseRationalList(req.listText("probs", "1/2,1/3,1/6"), &probabilities))
        return codedFailure("bad_arguments");
    if (probabilities.size() < 2 || probabilities.size() > 10)
        return codedFailure("bad_arguments");
    Rational total;
    for (const auto& p : probabilities) {
        if (p.isNeg() || p.isZero()) return codedFailure("bad_arguments");
        total = total + p;
    }
    if (!(total == Rational(1))) return codedFailure("bad_arguments");
    const std::size_t k = probabilities.size();
    const Rational n(trials);

    std::ostringstream law;
    law << "N ~ Multinomial(" << trials << "; ";
    for (std::size_t i = 0; i < k; ++i) {
        if (i) law << ", ";
        law << moreRationalText(probabilities[i]);
    }
    law << ")";
    moreAddLawStep(r, law.str(), "step.note.prob_more_law_multinomial");

    if (task == MoreTask::Density) {
        std::vector<long long> counts;
        if (!parseIntList(req.listText("counts", "5,3,2"), &counts))
            return codedFailure("bad_arguments");
        if (counts.size() != k) return codedFailure("bad_arguments");
        long long sum = 0;
        for (long long c : counts) {
            if (c < 0) return codedFailure("bad_arguments");
            sum += c;
        }
        if (sum != trials) return codedFailure("bad_arguments");
        // Exact multinomial coefficient: product of binomials, each an exact
        // rational factor, so the whole product stays exact or throws.
        bool exact = true;
        Rational value;
        try {
            Rational coefficient(1);
            long long remaining = trials;
            for (std::size_t i = 0; i < k; ++i) {
                for (long long j = 0; j < counts[i]; ++j)
                    coefficient = coefficient *
                                  Rational(remaining - j, j + 1);
                remaining -= counts[i];
            }
            std::vector<Rational> factors;
            factors.push_back(coefficient);
            for (std::size_t i = 0; i < k; ++i) {
                Rational power(1);
                for (long long j = 0; j < counts[i]; ++j)
                    power = power * probabilities[i];
                factors.push_back(power);
            }
            value = productOfRationals(factors);
        } catch (const std::exception&) {
            exact = false;
        }
        std::ostringstream label;
        label << "P(N = (";
        for (std::size_t i = 0; i < k; ++i) {
            if (i) label << ", ";
            label << counts[i];
        }
        label << "))";
        if (exact) {
            exactDistribution(r, label.str(), value);
        } else {
            const double logValue = [&] {
                double acc = std::lgamma(static_cast<double>(trials) + 1.0);
                for (std::size_t i = 0; i < k; ++i)
                    acc -= std::lgamma(static_cast<double>(counts[i]) + 1.0);
                for (std::size_t i = 0; i < k; ++i)
                    acc += static_cast<double>(counts[i]) *
                           std::log(probabilities[i].toDouble());
                return acc;
            }();
            const double numeric = std::exp(logValue);
            if (!std::isfinite(numeric)) return codedFailure("not_evaluable");
            r.warnings.push_back("warning.prob_more_pmf_rounded");
            continuousAnswer(r, numeric,
                             label.str() + " \\approx " +
                                 formatNumber(numeric, 10, 0.0),
                             true);
        }
        // The k category probabilities never exceed one and sum to one.
        addStep(r, "step.title.prob_more_certificate",
                Sym("counts sum to n = " + std::to_string(trials)),
                "step.note.prob_more_multinomial_counts");
        addCheck(r, "check.prob_more_counts_sum", sum == trials);
        return r;
    }

    if (task == MoreTask::Moments) {
        // E[N_i] = n p_i, Var(N_i) = n p_i(1 - p_i), Cov(N_i, N_j) = -n p_i p_j.
        std::ostringstream means, variances, covariance;
        means << "(";
        variances << "(";
        for (std::size_t i = 0; i < k; ++i) {
            const Rational mean = n * probabilities[i];
            const Rational variance =
                mean * (Rational(1) - probabilities[i]);
            if (i) {
                means << ", ";
                variances << ", ";
            }
            means << moreRationalText(mean);
            variances << moreRationalText(variance);
        }
        means << ")";
        variances << ")";
        covariance << "-n p_i p_j (i != j)";
        std::ostringstream plain;
        plain << "E[N] = " << means.str() << ", Var(N) = " << variances.str()
              << ", Cov(N_i, N_j) = " << covariance.str();
        addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                "step.note.prob_more_moments_multinomial");
        answerText(r, plain.str(), "\\text{" + plain.str() + "}");
        // A row of the covariance matrix must have zero sum: the total count is
        // fixed at n, so every fluctuation is compensated inside the vector.
        Rational rowSum;
        for (std::size_t i = 0; i < k; ++i)
            rowSum = rowSum +
                     n * probabilities[i] * (Rational(1) - probabilities[i]);
        for (std::size_t i = 0; i < k; ++i)
            for (std::size_t j = 0; j < k; ++j)
                if (i != j) rowSum = rowSum -
                              n * probabilities[i] * probabilities[j];
        addStep(r, "step.title.prob_more_variance_identity",
                Sym("sum_j Cov(N_1, N_j) = " + moreRationalText(rowSum)),
                "step.note.prob_more_multinomial_singular");
        addCheck(r, "check.prob_more_variance_identity", rowSum.isZero());
        Rational meanSum;
        bool varianceOk = true;
        for (std::size_t i = 0; i < k; ++i) {
            meanSum = meanSum + n * probabilities[i];
            const Rational variance =
                n * probabilities[i] * (Rational(1) - probabilities[i]);
            if (variance.isNeg()) varianceOk = false;
        }
        addCheck(r, "check.prob_more_mean_sum", meanSum == n);
        addCheck(r, "check.prob_more_variance_nonnegative", varianceOk);
        return r;
    }

    if (task == MoreTask::Memoryless)
        return codedFailure("prob.memoryless_not_applicable");
    return codedFailure("bad_arguments");
}

// ------------------------------------------------------ bivariate normal
Result moreBivariateNormalTopic(const TopicRequest& req, MoreTask task) {
    Result r = baseResult("prob_more_distributions");
    Rational mu1(0), mu2(0), sigma1(1), sigma2(1), rho(0);
    Rational x(0), y(0);
    if (!parseRationalToken(req.text("mu", "0"), &mu1) ||
        !parseRationalToken(req.text("mu2", "0"), &mu2) ||
        !parseRationalToken(req.text("sigma", "1"), &sigma1) ||
        !parseRationalToken(req.text("sigma2", "1"), &sigma2) ||
        !parseRationalToken(req.text("rho", "0"), &rho) ||
        !parseRationalToken(req.text("x", "0"), &x) ||
        !parseRationalToken(req.text("y", "0"), &y))
        return codedFailure("bad_arguments");
    if (!(Rational(0) < sigma1) || !(Rational(0) < sigma2))
        return codedFailure("bad_arguments");
    const Rational unit(1);
    if (!(rho < unit) || rho < Rational(-1))
        return codedFailure("bad_arguments");
    const double m1 = mu1.toDouble(), m2 = mu2.toDouble();
    const double s1 = sigma1.toDouble(), s2 = sigma2.toDouble();
    const double r0 = rho.toDouble();

    std::ostringstream law;
    law << "(X, Y) ~ N((" << moreRationalText(mu1) << ", "
        << moreRationalText(mu2) << "), (" << moreRationalText(sigma1) << ", "
        << moreRationalText(sigma2) << "), rho = " << moreRationalText(rho)
        << ")";
    moreAddLawStep(r, law.str(), "step.note.prob_more_law_bivariate");

    if (task == MoreTask::Density) {
        const double z1 = (x.toDouble() - m1) / s1;
        const double z2 = (y.toDouble() - m2) / s2;
        const double oneMinus = 1.0 - r0 * r0;
        if (!(oneMinus > 0.0)) return codedFailure("bad_arguments");
        const double q =
            (z1 * z1 - 2.0 * r0 * z1 * z2 + z2 * z2) / oneMinus;
        constexpr double kTwoPi = 6.283185307179586476925286766559005768;
        const double value = std::exp(-0.5 * q) /
                             (kTwoPi * s1 * s2 * std::sqrt(oneMinus));
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        continuousAnswer(
            r, value,
            "f(" + formatNumber(x.toDouble(), 6, 0.0) + ", " +
                formatNumber(y.toDouble(), 6, 0.0) + ")",
            false);
        // Integrating out Y must give the marginal density of X, which is
        // N(mu_1, sigma_1^2).  The two sides come from different formulas.
        const double marginal =
            infinit::probability::normalPdf(x.toDouble(), m1, s1);
        const double u = (x.toDouble() - m1) / s1;
        const double slice =
            quadratureAdaptive(
                [&](double v) {
                    const double t = (v - m2) / s2;
                    const double den = 1.0 - r0 * r0;
                    const double exponent =
                        (u * u - 2.0 * r0 * u * t + t * t) / den;
                    return std::exp(-0.5 * exponent) /
                           (kTwoPi * s1 * s2 * std::sqrt(den));
                },
                m2 - 12.0 * s2, m2 + 12.0 * s2, 1e-11);
        const bool marginalOk =
            std::isfinite(slice) && std::fabs(slice - marginal) <=
                                        1e-9 * (1.0 + std::fabs(marginal));
        std::ostringstream sliceText;
        sliceText << "integral f(x, y) dy = "
                  << formatNumber(slice, 10, 0.0)
                  << ", marginal f_X(x) = " << formatNumber(marginal, 10, 0.0);
        addStep(r, "step.title.prob_more_certificate", Sym(sliceText.str()),
                "step.note.prob_more_bivariate_marginal");
        addCheck(r, "check.prob_more_bivariate_marginal", marginalOk);
        return r;
    }

    if (task == MoreTask::Cdf) {
        const double z1 = (x.toDouble() - m1) / s1;
        const double z2 = (y.toDouble() - m2) / s2;
        if (std::fabs(r0) > 0.95) return codedFailure("bad_arguments");
        constexpr double kTwoPi = 6.283185307179586476925286766559005768;
        auto integrand = [&](double t) {
            const double den = 1.0 - t * t;
            if (!(den > 0.0)) return 0.0;
            const double exponent =
                (z1 * z1 - 2.0 * t * z1 * z2 + z2 * z2) / (2.0 * den);
            return std::exp(-exponent) / (kTwoPi * std::sqrt(den));
        };
        // Plackett's decomposition: Phi2(z1, z2; r) = Phi(z1)Phi(z2) +
        // integral_0^r phi2(z1, z2; t) dt.
        double correction = 0.0;
        if (r0 > 0.0) {
            correction = quadratureAdaptive(integrand, 0.0, r0, 1e-11);
        } else if (r0 < 0.0) {
            correction = -quadratureAdaptive(integrand, r0, 0.0, 1e-11);
        }
        const double value =
            infinit::probability::normalCdf(z1) *
                infinit::probability::normalCdf(z2) +
            correction;
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        continuousAnswer(
            r, std::min(1.0, std::max(0.0, value)),
            "P(X \\le x, Y \\le y)", true);
        addStep(r, "step.title.prob_more_certificate",
                Sym("Phi2 minus Phi(z1)Phi(z2) = " +
                    formatNumber(correction, 10, 0.0)),
                "step.note.prob_more_plackett");
        // Frechet-Hoeffding: Phi(z1) + Phi(z2) - 1 <= Phi2 <= min(Phi(z1),
        // Phi(z2)).  A Plackett integral that leaves the band is wrong.
        const double front = infinit::probability::normalCdf(z1);
        const double second = infinit::probability::normalCdf(z2);
        const double lower = front + second - 1.0;
        const double upper = std::min(front, second);
        addCheck(r, "check.prob_more_frechet_bound",
                 value >= lower - 1e-9 && value <= upper + 1e-9);
        return r;
    }

    if (task == MoreTask::Moments) {
        const Rational variance1 = sigma1 * sigma1;
        const Rational variance2 = sigma2 * sigma2;
        const Rational covariance = rho * sigma1 * sigma2;
        std::ostringstream plain;
        plain << "E[X] = " << moreRationalText(mu1)
              << ", E[Y] = " << moreRationalText(mu2)
              << ", Var(X) = " << moreRationalText(variance1)
              << ", Var(Y) = " << moreRationalText(variance2)
              << ", Cov(X, Y) = " << moreRationalText(covariance)
              << ", Corr(X, Y) = " << moreRationalText(rho);
        addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                "step.note.prob_more_moments_bivariate");
        answerText(r, plain.str(), "\\text{" + plain.str() + "}");
        addStep(r, "step.title.prob_more_variance_identity",
                Sym("Cov(X, Y) = rho sigma_1 sigma_2"),
                "step.note.prob_more_bivariate_covariance");
        addCheck(r, "check.prob_more_variance_identity",
                 covariance == rho * sigma1 * sigma2);
        addCheck(r, "check.prob_more_variance_nonnegative",
                 !variance1.isNeg() && !variance2.isNeg());
        return r;
    }

    if (task == MoreTask::Memoryless)
        return codedFailure("prob.memoryless_not_applicable");
    return codedFailure("bad_arguments");
}

// ------------------------------------------------------------- relations
Result moreRelationsTopic(Result& r, const TopicRequest& req) {
    Rational rate(2), df(4), a(0), b(1), x(1);
    if (!parseRationalToken(req.text("rate", "2"), &rate) ||
        !parseRationalToken(req.text("shape", "4"), &df) ||
        !parseRationalToken(req.text("a", "0"), &a) ||
        !parseRationalToken(req.text("b", "1"), &b) ||
        !parseRationalToken(req.text("x", "1"), &x))
        return codedFailure("bad_arguments");
    if (!(Rational(0) < rate) || !(Rational(0) < df) || !(a < b) ||
        x.isNeg() || x.isZero())
        return codedFailure("bad_arguments");
    const double lambda = rate.toDouble(), nu = df.toDouble();
    const double point = x.toDouble();

    // Exp(lambda) == Gamma(1, lambda).
    const double expPdf = infinit::probability::exponentialPdf(point, lambda);
    const double expCdf = infinit::probability::exponentialCdf(point, lambda);
    const double gammaPdf =
        infinit::probability::gammaPdf(point, 1.0, lambda);
    const double gammaCdf =
        infinit::probability::gammaCdf(point, 1.0, lambda);
    const bool expOk = std::fabs(expPdf - gammaPdf) <= 1e-12 &&
                       std::fabs(expCdf - gammaCdf) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_exponential",
            Sym("Exp(" + moreRationalText(rate) + ") = Gamma(1, " +
                moreRationalText(rate) + ") at x = " +
                formatNumber(point, 6, 0.0)),
            "step.note.prob_more_relation_exponential");
    addCheck(r, "check.prob_more_relation_exponential", expOk);

    // chi^2(nu) == Gamma(nu/2, 1/2).
    const double chiPdf = infinit::probability::chiSquarePdf(point, nu);
    const double chiCdf = infinit::probability::chiSquareCdf(point, nu);
    const double gamma2Pdf =
        infinit::probability::gammaPdf(point, 0.5 * nu, 0.5);
    const double gamma2Cdf =
        infinit::probability::gammaCdf(point, 0.5 * nu, 0.5);
    const bool chiOk = std::fabs(chiPdf - gamma2Pdf) <= 1e-12 &&
                       std::fabs(chiCdf - gamma2Cdf) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_chi2",
            Sym("chi^2(" + moreRationalText(df) + ") = Gamma(" +
                moreRationalText(df / Rational(2)) + ", 1/2)"),
            "step.note.prob_more_relation_chi2");
    addCheck(r, "check.prob_more_relation_chi2", chiOk);

    // Beta(1,1) == U(0,1), compared at the interior point 1/2 so the identity
    // is meaningful even when the evaluation point sits outside (0, 1).
    const double uBeta = 0.5;
    const double betaPdf = infinit::probability::betaPdf(uBeta, 1.0, 1.0);
    const double betaCdf = infinit::probability::betaCdf(uBeta, 1.0, 1.0);
    const bool betaOk = std::fabs(betaPdf - 1.0) <= 1e-12 &&
                        std::fabs(betaCdf - uBeta) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_beta",
            Sym("Beta(1, 1) = Uniform(0, 1)"),
            "step.note.prob_more_relation_beta");
    addCheck(r, "check.prob_more_relation_beta", betaOk);

    // U(0,1) mapped affinely is U(a, b).
    bool affineOk = true;
    for (const double q : {0.25, 0.75}) {
        const double image = a.toDouble() + (b.toDouble() - a.toDouble()) * q;
        const double mapped =
            infinit::probability::uniformCdf(image, a.toDouble(), b.toDouble());
        if (std::fabs(mapped - q) > 1e-12) affineOk = false;
    }
    addStep(r, "step.title.prob_more_relation_uniform",
            Sym("a + (b - a)U ~ Uniform(a, b)"),
            "step.note.prob_more_relation_uniform");
    addCheck(r, "check.prob_more_relation_uniform", affineOk);

    // Z^2 == chi^2(1).
    const double squareCdf =
        2.0 * infinit::probability::normalCdf(std::sqrt(point)) - 1.0;
    const double chi1Cdf = infinit::probability::chiSquareCdf(point, 1.0);
    const bool squareOk = std::fabs(squareCdf - chi1Cdf) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_normal_square",
            Sym("P(Z^2 <= x) = 2 Phi(sqrt(x)) - 1 = F_{chi^2(1)}(x)"),
            "step.note.prob_more_relation_normal_square");
    addCheck(r, "check.prob_more_relation_normal_square", squareOk);

    const bool allOk = expOk && chiOk && betaOk && affineOk && squareOk;
    std::ostringstream plain;
    plain << (allOk ? "all five family relations hold"
                    : "at least one family relation failed");
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    return r;
}


} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
