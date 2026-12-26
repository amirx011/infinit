// infinit — discrete mathematics and probability workbenches: univariate extra distributions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ------------------------------------------------------------ univariate
Result moreUnivariateTopic(Result& r, const TopicRequest& req, MoreFamily family,
                           MoreTask task) {
    Rational x(1);
    if (!parseRationalToken(req.text("x", "1"), &x))
        return codedFailure("bad_arguments");
    const double xd = x.toDouble();
    if (!std::isfinite(xd) || std::fabs(xd) > 1e4)
        return codedFailure("bad_arguments");
    const std::string at = formatNumber(xd, 6, 0.0);

    auto densityAnswer = [&](const Rational& value, const std::string& label) {
        return exactMoment(r, label, value);
    };
    auto probabilityAnswer = [&](const Rational& value,
                                 const std::string& label) {
        return exactDistribution(r, label, value);
    };

    if (family == MoreFamily::Uniform) {
        Rational a(0), b(1);
        if (!parseRationalToken(req.text("a", "0"), &a) ||
            !parseRationalToken(req.text("b", "1"), &b))
            return codedFailure("bad_arguments");
        if (!(a < b) || std::fabs(a.toDouble()) > 1e6 ||
            std::fabs(b.toDouble()) > 1e6)
            return codedFailure("bad_arguments");
        const double ad = a.toDouble(), bd = b.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::uniformPdf(v, ad, bd);
        };
        auto cdf = [&](double v) {
            return infinit::probability::uniformCdf(v, ad, bd);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r, "X ~ Uniform(" + moreRationalText(a) + ", " +
                              moreRationalText(b) + ")",
                       "step.note.prob_more_law_uniform");
        if (task == MoreTask::Density) {
            Rational value(0);
            if (!(x < a) && !(b < x)) value = Rational(1) / (b - a);
            densityAnswer(value, "f(" + at + ")");
            moreAddPdfCdfCertificate(r, pdf, cdf, ad, std::min(std::max(xd, ad), bd));
            return r;
        }
        if (task == MoreTask::Cdf) {
            Rational value(0);
            if (x < b) {
                value = (x - a) / (b - a);
                if (value.isNeg()) value = Rational(0);
            } else {
                value = Rational(1);
            }
            probabilityAnswer(value, "P(X <= " + at + ")");
            moreAddPdfCdfCertificate(r, pdf, cdf, ad, std::min(std::max(xd, ad), bd));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || Rational(1) < x)
                return codedFailure("bad_arguments");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            densityAnswer(a + x * (b - a), "F^{-1}(" + at + ")");
            const double q = (a + x * (b - a)).toDouble();
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(q) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = (a + b) / Rational(2);
            const Rational second =
                (a * a + a * b + b * b) / Rational(3);
            const Rational variance = second - mean * mean;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, bd, ad, mean.toDouble());
            return r;
        }
        // Memoryless: the uniform is the textbook counter-example.
        const Rational s = a + (b - a) / Rational(2);
        const Rational t = (b - a) / Rational(4);
        auto S = [&](const Rational& v) { return 1.0 - cdf(v.toDouble()); };
        const double left = S(s + t) / S(s);
        const double right = S(t);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::UniformDisc) {
        long long a = 0, b = 1;
        if (!intParam(req, "a", 0, &a) || !intParam(req, "b", 1, &b))
            return codedFailure("bad_arguments");
        if (a > b || b - a > 1000000) return codedFailure("bad_arguments");
        const Rational ra(a), rb(b);
        const long long count = b - a + 1;
        const Rational n(count);
        moreAddLawStep(r,
                       "X ~ Uniform{" + std::to_string(a) + ", ..., " +
                           std::to_string(b) + "}",
                       "step.note.prob_more_law_uniform_disc");
        auto pmf = [&](double v) {
            const double k = std::floor(v + 0.5);
            if (std::fabs(v - k) > 1e-9 || k < static_cast<double>(a) ||
                k > static_cast<double>(b))
                return 0.0;
            return 1.0 / static_cast<double>(count);
        };
        auto cdf = [&](double v) {
            const double k = std::floor(v);
            if (k < static_cast<double>(a)) return 0.0;
            if (k >= static_cast<double>(b)) return 1.0;
            return (k - static_cast<double>(a) + 1.0) /
                   static_cast<double>(count);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        if (task == MoreTask::Density) {
            Rational value(0);
            if (x.isInt() && !(x < ra) && !(rb < x)) value = Rational(1) / n;
            densityAnswer(value, "P(X = " + moreRationalText(x) + ")");
            moreAddPmfSumCertificate(r, pmf, cdf, a, b);
            return r;
        }
        if (task == MoreTask::Cdf) {
            Rational value(0);
            const double k = std::floor(xd);
            if (k < static_cast<double>(a)) {
                value = Rational(0);
            } else if (k >= static_cast<double>(b)) {
                value = Rational(1);
            } else {
                value = Rational(static_cast<long long>(k) - a + 1) / n;
            }
            probabilityAnswer(value, "P(X <= " + at + ")");
            moreAddPmfSumCertificate(r, pmf, cdf, a, b);
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || Rational(1) < x)
                return codedFailure("bad_arguments");
            // Smallest k with (k - a + 1)/count >= p.
            long long chosen = a;
            if (!x.isZero()) {
                const Rational index = x * n;
                long long ceiling = static_cast<long long>(
                    std::ceil(index.toDouble() - 1e-12));
                if (static_cast<double>(ceiling) < index.toDouble() - 1e-9)
                    ++ceiling;
                if (ceiling < 1) ceiling = 1;
                chosen = a + ceiling - 1;
                if (chosen > b) chosen = b;
            }
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            densityAnswer(Rational(chosen), "F^{-1}(" + at + ")");
            const Rational reached = Rational(chosen) - ra + Rational(1);
            const bool above =
                !(reached / n < x);
            const bool below =
                chosen == a ||
                (Rational(chosen - 1) - ra + Rational(1)) / n < x;
            addCheck(r, "check.prob_more_quantile_inverts", above && below);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = (ra + rb) / Rational(2);
            // sum_{k=a}^{b} k^2 via the closed form for the first b squares.
            auto squareSum = [](long long top) {
                return Rational(top) * Rational(top + 1) *
                       Rational(2 * top + 1) / Rational(6);
            };
            Rational second;
            try {
                second = (squareSum(b) -
                          (a > 0 ? squareSum(a - 1) : Rational(0))) /
                         n;
            } catch (const std::exception&) {
                return codedFailure("integer_overflow");
            }
            const Rational variance = second - mean * mean;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, static_cast<double>(b),
                                 static_cast<double>(a), mean.toDouble());
            return r;
        }
        const Rational s = ra + (rb - ra) / Rational(2);
        const Rational t = (rb - ra) / Rational(4);
        auto S = [&](const Rational& v) { return 1.0 - cdf(v.toDouble()); };
        const double left = S(s + t) / S(s);
        const double right = S(t);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Exponential) {
        Rational rate(2);
        if (!parseRationalToken(req.text("rate", "2"), &rate) || !(Rational(0) < rate))
            return codedFailure("bad_arguments");
        const double lambda = rate.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::exponentialPdf(v, lambda);
        };
        auto cdf = [&](double v) {
            return infinit::probability::exponentialCdf(v, lambda);
        };
        auto survival = [&](double v) {
            return v < 0.0 ? 1.0 : std::exp(-lambda * v);
        };
        moreAddLawStep(r, "X ~ Exp(" + moreRationalText(rate) + ")",
                       "step.note.prob_more_law_exponential");
        if (task == MoreTask::Density) {
            if (x.isNeg()) {
                densityAnswer(Rational(0), "f(" + at + ")");
            } else {
                const double value =
                    infinit::probability::exponentialPdf(xd, lambda);
                continuousAnswer(r, value,
                                 "f(" + at + ") = \\lambda e^{-\\lambda x}", false);
            }
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Cdf) {
            if (x.isNeg()) {
                probabilityAnswer(Rational(0), "P(X <= " + at + ")");
            } else {
                continuousAnswer(r, infinit::probability::exponentialCdf(xd, lambda),
                                 "F(" + at + ") = 1 - e^{-\\lambda x}", true);
            }
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)))
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::exponentialQuantile(xd, lambda);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value,
                             "F^{-1}(" + at + ") = -\\ln(1 - p)/\\lambda", false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = Rational(1) / rate;
            const Rational second = Rational(2) / (rate * rate);
            const Rational variance = second - mean * mean;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, 60.0 / lambda, 0.0,
                                 mean.toDouble());
            return r;
        }
        // Memoryless: the defining property, at s = t = 1/lambda.
        const Rational s = Rational(1) / rate;
        const double left = survival(2.0 * s.toDouble()) / survival(s.toDouble());
        const double right = survival(s.toDouble());
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless_exponential");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Weibull) {
        Rational shape(3), scale(1);
        if (!parseRationalToken(req.text("shape", "3"), &shape) ||
            !parseRationalToken(req.text("scale", "1"), &scale) ||
            !(Rational(0) < shape) || !(Rational(0) < scale))
            return codedFailure("bad_arguments");
        const double k = shape.toDouble(), lambda = scale.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::weibullPdf(v, k, lambda);
        };
        auto cdf = [&](double v) {
            return infinit::probability::weibullCdf(v, k, lambda);
        };
        auto survival = [&](double v) {
            return v < 0.0 ? 1.0
                           : std::exp(-std::pow(v / lambda, k));
        };
        moreAddLawStep(r,
                       "X ~ Weibull(k = " + moreRationalText(shape) +
                           ", \\lambda = " + moreRationalText(scale) + ")",
                       "step.note.prob_more_law_weibull");
        if (task == MoreTask::Density) {
            const double value = infinit::probability::weibullPdf(xd, k, lambda);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            continuousAnswer(
                r, value,
                "f(" + at + ") = (k/\\lambda)(x/\\lambda)^{k-1} e^{-(x/\\lambda)^k}",
                false);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(r, infinit::probability::weibullCdf(xd, k, lambda),
                             "F(" + at + ") = 1 - e^{-(x/\\lambda)^k}", true);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)))
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::weibullQuantile(xd, k, lambda);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value,
                             "F^{-1}(" + at +
                                 ") = \\lambda(-\\ln(1 - p))^{1/k}",
                             false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const double mean = lambda * std::exp(std::lgamma(1.0 + 1.0 / k));
            const double second =
                lambda * lambda * std::exp(std::lgamma(1.0 + 2.0 / k));
            const double variance = second - mean * mean;
            if (!std::isfinite(mean) || !std::isfinite(variance) ||
                variance < -1e-9)
                return codedFailure("not_evaluable");
            std::ostringstream plain;
            plain << "E[X] = \\lambda Gamma(1 + 1/k) = "
                  << formatNumber(mean, 10, 0.0) << ", E[X^2] = \\lambda^2 Gamma(1 + 2/k) = "
                  << formatNumber(second, 10, 0.0) << ", Var(X) = "
                  << formatNumber(variance, 10, 0.0);
            addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                    "step.note.prob_more_moments_gamma");
            answerNumeric(r, mean, "\\text{" + plain.str() + "}");
            addCheck(r, "check.prob_more_variance_identity",
                     std::fabs(variance - (second - mean * mean)) <=
                         1e-12 * (1.0 + std::fabs(variance)));
            addCheck(r, "check.prob_more_variance_nonnegative", variance >= 0.0);
            moreAddMeanTailCheck(r, survival, cdf,
                                 60.0 * lambda *
                                     std::pow(std::log(1e12), 1.0 / k),
                                 0.0, mean);
            return r;
        }
        const double s = lambda;
        const double left = survival(2.0 * s) / survival(s);
        const double right = survival(s);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                shape.isOne() ? "step.note.prob_more_memoryless_exponential"
                              : "step.note.prob_more_memoryless_weibull");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Lognormal) {
        Rational mu(0), sigma(1);
        if (!parseRationalToken(req.text("mu", "0"), &mu) ||
            !parseRationalToken(req.text("sigma", "1"), &sigma) ||
            !(Rational(0) < sigma))
            return codedFailure("bad_arguments");
        const double m = mu.toDouble(), s = sigma.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::lognormalPdf(v, m, s);
        };
        auto cdf = [&](double v) {
            return infinit::probability::lognormalCdf(v, m, s);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r,
                       "X ~ LogNormal(\\mu = " + moreRationalText(mu) +
                           ", \\sigma = " + moreRationalText(sigma) + ")",
                       "step.note.prob_more_law_lognormal");
        if (task == MoreTask::Density) {
            const double value = infinit::probability::lognormalPdf(xd, m, s);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            continuousAnswer(
                r, value,
                "f(" + at +
                    ") = \\frac{1}{x\\sigma\\sqrt{2\\pi}}"
                    "e^{-(\\ln x - \\mu)^2/(2\\sigma^2)}",
                false);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(
                r, infinit::probability::lognormalCdf(xd, m, s),
                "F(" + at + ") = \\Phi((\\ln x - \\mu)/\\sigma)", true);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)) || x.isZero())
                return codedFailure("bad_arguments");
            const double value = infinit::probability::lognormalQuantile(xd, m, s);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(
                r, value,
                "F^{-1}(" + at +
                    ") = e^{\\mu + \\sigma\\Phi^{-1}(p)}",
                false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const double mean = std::exp(m + 0.5 * s * s);
            const double second = std::exp(2.0 * m + 2.0 * s * s);
            const double variance = (std::exp(s * s) - 1.0) * std::exp(2.0 * m + s * s);
            if (!std::isfinite(mean) || !std::isfinite(variance))
                return codedFailure("not_evaluable");
            std::ostringstream plain;
            plain << "E[X] = e^{\\mu + \\sigma^2/2} = "
                  << formatNumber(mean, 10, 0.0)
                  << ", E[X^2] = e^{2\\mu + 2\\sigma^2} = "
                  << formatNumber(second, 10, 0.0) << ", Var(X) = "
                  << formatNumber(variance, 10, 0.0);
            addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                    "step.note.prob_more_moments_lognormal");
            answerNumeric(r, mean, "\\text{" + plain.str() + "}");
            addCheck(r, "check.prob_more_variance_identity",
                     std::fabs(variance - (second - mean * mean)) <=
                         1e-9 * (1.0 + std::fabs(variance)));
            addCheck(r, "check.prob_more_variance_nonnegative", variance >= 0.0);
            // E[X] = integral e^{mu + sigma z} phi(z) dz: integrating in the
            // normal score keeps the rule well scaled, where integrating the
            // density over [0, exp(mu + 20 sigma)] would not.
            const double scoreMean = quadratureAdaptive(
                [&](double z) {
                    return std::exp(m + s * z) *
                           std::exp(-0.5 * z * z) / 2.5066282746310005024;
                },
                -12.0, 12.0, 1e-12);
            std::ostringstream tail;
            tail << "integral e^{mu + sigma z} phi(z) dz = "
                 << formatNumber(scoreMean, 10, 0.0)
                 << ", E[X] = " << formatNumber(mean, 10, 0.0);
            addStep(r, "step.title.prob_more_mean_tail", Sym(tail.str()),
                    "step.note.prob_more_mean_tail");
            addCheck(r, "check.prob_more_mean_tail",
                     std::isfinite(scoreMean) &&
                         std::fabs(scoreMean - mean) <=
                             1e-9 * (1.0 + std::fabs(mean)));
            return r;
        }
        const double left = survival(2.0) / survival(1.0);
        const double right = survival(1.0);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Cauchy) {
        Rational location(0), scale(1);
        if (!parseRationalToken(req.text("mu", "0"), &location) ||
            !parseRationalToken(req.text("scale", "1"), &scale) ||
            !(Rational(0) < scale))
            return codedFailure("bad_arguments");
        const double x0 = location.toDouble(), gamma = scale.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::cauchyPdf(v, x0, gamma);
        };
        auto cdf = [&](double v) {
            return infinit::probability::cauchyCdf(v, x0, gamma);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r,
                       "X ~ Cauchy(x_0 = " + moreRationalText(location) +
                           ", \\gamma = " + moreRationalText(scale) + ")",
                       "step.note.prob_more_law_cauchy");
        if (task == MoreTask::Density) {
            continuousAnswer(
                r, infinit::probability::cauchyPdf(xd, x0, gamma),
                "f(" + at + ") = \\frac{1}{\\pi\\gamma[1 + ((x - x_0)/\\gamma)^2]}",
                false);
            moreAddPdfCdfCertificate(r, pdf, cdf, x0 - 40.0 * gamma,
                                     std::max(xd, x0 - 40.0 * gamma));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(
                r, infinit::probability::cauchyCdf(xd, x0, gamma),
                "F(" + at + ") = \\frac{1}{2} + \\frac{1}{\\pi}\\arctan\\frac{x - x_0}{\\gamma}",
                true);
            moreAddPdfCdfCertificate(r, pdf, cdf, x0 - 40.0 * gamma,
                                     std::max(xd, x0 - 40.0 * gamma));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)) || x.isZero())
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::cauchyQuantile(xd, x0, gamma);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value,
                             "F^{-1}(" + at +
                                 ") = x_0 + \\gamma\\tan(\\pi(p - 1/2))",
                             false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) return codedFailure("prob.moment_undefined");
        const double s = x0;
        const double left = survival(s + gamma) / survival(s);
        const double right = survival(gamma);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Laplace) {
        Rational location(0), scale(1);
        if (!parseRationalToken(req.text("mu", "0"), &location) ||
            !parseRationalToken(req.text("scale", "1"), &scale) ||
            !(Rational(0) < scale))
            return codedFailure("bad_arguments");
        const double mu = location.toDouble(), b = scale.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::laplacePdf(v, mu, b);
        };
        auto cdf = [&](double v) {
            return infinit::probability::laplaceCdf(v, mu, b);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r,
                       "X ~ Laplace(\\mu = " + moreRationalText(location) +
                           ", b = " + moreRationalText(scale) + ")",
                       "step.note.prob_more_law_laplace");
        if (task == MoreTask::Density) {
            continuousAnswer(
                r, infinit::probability::laplacePdf(xd, mu, b),
                "f(" + at + ") = \\frac{1}{2b}e^{-|x - \\mu|/b}", false);
            moreAddPdfCdfCertificate(r, pdf, cdf, mu - 40.0 * b,
                                     std::max(xd, mu - 40.0 * b));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(
                r, infinit::probability::laplaceCdf(xd, mu, b),
                "F(" + at + ")", true);
            moreAddPdfCdfCertificate(r, pdf, cdf, mu - 40.0 * b,
                                     std::max(xd, mu - 40.0 * b));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)) || x.isZero())
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::laplaceQuantile(xd, mu, b);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value, "F^{-1}(" + at + ")", false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = location;
            const Rational second =
                Rational(2) * scale * scale + location * location;
            const Rational variance = Rational(2) * scale * scale;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, mu + 60.0 * b,
                                 mu - 60.0 * b, mean.toDouble());
            return r;
        }
        const double s = mu;
        const double left = survival(s + b) / survival(s);
        const double right = survival(b);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    // Pareto: scale is the support minimum x_m, shape is the tail exponent.
    Rational scale(1), shape(3);
    if (!parseRationalToken(req.text("scale", "1"), &scale) ||
        !parseRationalToken(req.text("shape", "3"), &shape) ||
        !(Rational(0) < scale) || !(Rational(0) < shape))
        return codedFailure("bad_arguments");
    const double xm = scale.toDouble(), alpha = shape.toDouble();
    auto pdf = [&](double v) {
        return infinit::probability::paretoPdf(v, xm, alpha);
    };
    auto cdf = [&](double v) {
        return infinit::probability::paretoCdf(v, xm, alpha);
    };
    auto survival = [&](double v) {
        return v <= xm ? 1.0 : std::pow(xm / v, alpha);
    };
    moreAddLawStep(r,
                   "X ~ Pareto(x_m = " + moreRationalText(scale) +
                       ", \\alpha = " + moreRationalText(shape) + ")",
                   "step.note.prob_more_law_pareto");
    if (task == MoreTask::Density) {
        const double value = infinit::probability::paretoPdf(xd, xm, alpha);
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        continuousAnswer(
            r, value,
            "f(" + at + ") = \\frac{\\alpha x_m^{\\alpha}}{x^{\\alpha+1}}",
            false);
        moreAddPdfCdfCertificate(r, pdf, cdf, xm, std::max(xd, xm));
        return r;
    }
    if (task == MoreTask::Cdf) {
        continuousAnswer(r, infinit::probability::paretoCdf(xd, xm, alpha),
                         "F(" + at + ") = 1 - (x_m/x)^{\\alpha}", true);
        moreAddPdfCdfCertificate(r, pdf, cdf, xm, std::max(xd, xm));
        return r;
    }
    if (task == MoreTask::Quantile) {
        if (x.isNeg() || !(x < Rational(1)))
            return codedFailure("bad_arguments");
        const double value =
            infinit::probability::paretoQuantile(xd, xm, alpha);
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        addStep(r, "step.title.prob_more_quantile_definition",
                Sym("F(q) = p = " + at),
                "step.note.prob_more_quantile_definition");
        continuousAnswer(r, value,
                         "F^{-1}(" + at +
                             ") = x_m(1 - p)^{-1/\\alpha}",
                         false);
        addCheck(r, "check.prob_more_quantile_inverts",
                 std::fabs(cdf(value) - xd) <= 1e-9);
        return r;
    }
    if (task == MoreTask::Moments) {
        // The mean needs alpha > 1 and the variance alpha > 2; refusing is the
        // honest answer, not a huge number.
        if (!(Rational(2) < shape)) return codedFailure("prob.moment_undefined");
        const Rational mean = shape * scale / (shape - Rational(1));
        const Rational second =
            shape * scale * scale / (shape - Rational(2));
        const Rational variance = second - mean * mean;
        moreExactMoments(r,
                         {{"E[X]", mean}, {"E[X^2]", second},
                          {"Var(X)", variance}},
                         second, mean, variance);
        // The tail identity starts at the support minimum here: S is exactly 1
        // on [0, x_m], and a step in the integrand would defeat the adaptive
        // rule.
        // Integrate in u = ln(v/x_m): S(x_m e^u) e^u = e^{(1-alpha)u}, which is
        // smooth on a small interval.  Direct quadrature over [x_m, 10^7 x_m]
        // would put the whole mass next to the left endpoint.
        const double logTail = quadratureAdaptive(
            [&](double u) { return std::exp((1.0 - alpha) * u); }, 0.0,
            std::log(1e7), 1e-12);
        const double tail = xm * (1.0 + logTail);
        std::ostringstream tailText;
        tailText << "x_m + integral S = " << formatNumber(tail, 10, 0.0)
                 << ", E[X] = " << formatNumber(mean.toDouble(), 10, 0.0);
        addStep(r, "step.title.prob_more_mean_tail", Sym(tailText.str()),
                "step.note.prob_more_mean_tail");
        addCheck(r, "check.prob_more_mean_tail",
                 std::isfinite(tail) &&
                     std::fabs(tail - mean.toDouble()) <=
                         1e-9 * (1.0 + std::fabs(mean.toDouble())));
        return r;
    }
    // Pareto is memoryless in the scale-free sense: dividing by a threshold
    // leaves the same tail exponent.
    const double s = xm;
    const double left = survival(2.0 * s) / survival(s);
    const double right = std::pow(2.0, -alpha);
    std::ostringstream out;
    out << "P(X > 2s | X > s) = " << formatNumber(left, 10, 0.0)
        << ", 2^(-alpha) = " << formatNumber(right, 10, 0.0);
    addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
            "step.note.prob_more_memoryless_pareto");
    answerText(r, out.str(), "\\text{" + out.str() + "}");
    std::ostringstream memorylessCertificate;
    memorylessCertificate << "|difference| = "
                           << formatNumber(std::fabs(left - right), 10, 0.0);
    addStep(r, "step.title.prob_more_certificate",
            Sym(memorylessCertificate.str()),
            "step.note.prob_more_memoryless_certificate");
    addCheck(r, "check.prob_more_memoryless",
             std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
    return r;
}


} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
