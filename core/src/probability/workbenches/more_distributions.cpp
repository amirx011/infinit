// infinit — discrete mathematics and probability workbenches: more_distributions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

bool moreParseFamily(const std::string& text, MoreFamily* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "uniform" || name == "uniform_cont" || name == "uniform_continuous") {
        *out = MoreFamily::Uniform;
    } else if (name == "uniform_disc" || name == "uniform_discrete" ||
               name == "uniform_int") {
        *out = MoreFamily::UniformDisc;
    } else if (name == "exponential" || name == "exp") {
        *out = MoreFamily::Exponential;
    } else if (name == "weibull") {
        *out = MoreFamily::Weibull;
    } else if (name == "lognormal" || name == "log_normal") {
        *out = MoreFamily::Lognormal;
    } else if (name == "cauchy") {
        *out = MoreFamily::Cauchy;
    } else if (name == "laplace" || name == "double_exponential") {
        *out = MoreFamily::Laplace;
    } else if (name == "pareto") {
        *out = MoreFamily::Pareto;
    } else if (name == "multinomial") {
        *out = MoreFamily::Multinomial;
    } else if (name == "bivariate_normal" || name == "bvn" ||
               name == "normal2") {
        *out = MoreFamily::BivariateNormal;
    } else {
        return false;
    }
    return true;
}

bool moreParseTask(const std::string& text, MoreTask* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "density" || name == "pdf" || name == "pmf") {
        *out = MoreTask::Density;
    } else if (name == "cdf") {
        *out = MoreTask::Cdf;
    } else if (name == "moments" || name == "summary") {
        *out = MoreTask::Moments;
    } else if (name == "quantile") {
        *out = MoreTask::Quantile;
    } else if (name == "memoryless") {
        *out = MoreTask::Memoryless;
    } else if (name == "relations") {
        *out = MoreTask::Relations;
    } else {
        return false;
    }
    return true;
}

std::string moreRationalText(const Rational& value) {
    return toPlain(Num(value));
}

/// A density evaluated by quadrature is only ever a certificate for a value
/// the caller already knows; a finite window keeps the rule convergent on a
/// density with unbounded support.
bool morePdfCdfCheck(const std::function<double(double)>& pdf,
                     const std::function<double(double)>& cdf, double from,
                     double to, double* integralOut, double* deltaOut) {
    if (!(to > from) || !std::isfinite(from) || !std::isfinite(to)) return false;
    const double integral = quadratureAdaptive(pdf, from, to);
    const double delta = cdf(to) - cdf(from);
    if (!std::isfinite(integral) || !std::isfinite(delta)) return false;
    *integralOut = integral;
    *deltaOut = delta;
    return std::fabs(integral - delta) <= 1e-9 * (1.0 + std::fabs(delta));
}

/// Report the density/CDF identity as a step and a check.  The two numbers come
/// from different code paths — adaptive quadrature of the density and the
/// closed-form CDF — so agreement is evidence the formulas are right.
void moreAddPdfCdfCertificate(Result& r,
                              const std::function<double(double)>& pdf,
                              const std::function<double(double)>& cdf,
                              double from, double to) {
    double integral = 0.0, delta = 0.0;
    const bool ok = morePdfCdfCheck(pdf, cdf, from, to, &integral, &delta);
    std::ostringstream out;
    out << "integral f = " << formatNumber(integral, 10, 0.0)
        << ", F(" << formatNumber(to, 6, 0.0) << ") - F("
        << formatNumber(from, 6, 0.0) << ") = " << formatNumber(delta, 10, 0.0);
    addStep(r, "step.title.prob_more_certificate", Sym(out.str()),
            "step.note.prob_more_pdf_cdf");
    addCheck(r, "check.prob_more_pdf_cdf_consistent", ok);
}

/// Discrete analogue of the density/CDF identity: the pmf over the support
/// must sum to one and the CDF must jump by the same mass.
void moreAddPmfSumCertificate(Result& r,
                              const std::function<double(double)>& pmf,
                              const std::function<double(double)>& cdf,
                              long long from, long long to) {
    double mass = 0.0;
    for (long long k = from; k <= to; ++k) mass += pmf(static_cast<double>(k));
    const double jump = cdf(static_cast<double>(to)) -
                        cdf(static_cast<double>(from) - 1.0);
    const bool ok = std::isfinite(mass) && std::isfinite(jump) &&
                    std::fabs(mass - 1.0) <= 1e-12 &&
                    std::fabs(jump - 1.0) <= 1e-12;
    std::ostringstream out;
    out << "sum p(k) = " << formatNumber(mass, 10, 0.0)
        << ", F(" << to << ") - F(" << (from - 1) << ") = "
        << formatNumber(jump, 10, 0.0);
    addStep(r, "step.title.prob_more_certificate", Sym(out.str()),
            "step.note.prob_more_pmf_sum");
    addCheck(r, "check.prob_more_pmf_normalized", ok);
}

/// Report the law itself: the distribution, its parameters and the support.
void moreAddLawStep(Result& r, const std::string& law, const std::string& noteKey) {
    addStep(r, "step.title.prob_more_law", Sym(law), noteKey);
}

/// Exact moments answer.  `pairs` holds the labels and values in display order;
/// the variance identity is checked on the last entry.
Result moreExactMoments(Result& r,
                        const std::vector<std::pair<std::string, Rational>>& pairs,
                        const Rational& second, const Rational& mean,
                        const Rational& variance) {
    if (pairs.empty()) return codedFailure("bad_arguments");
    std::ostringstream plain;
    for (std::size_t i = 0; i < pairs.size(); ++i) {
        if (i) plain << ", ";
        plain << pairs[i].first << " = " << moreRationalText(pairs[i].second);
    }
    addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
            "step.note.prob_more_moments_exact");
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    const Rational identity = second + Rational(-1) * mean * mean;
    addStep(r, "step.title.prob_more_variance_identity",
            Sym("Var(X) = E[X^2] - E[X]^2 = " + moreRationalText(variance)),
            "step.note.prob_more_variance_identity");
    addCheck(r, "check.prob_more_variance_identity", identity == variance);
    addCheck(r, "check.prob_more_variance_nonnegative", !variance.isNeg());
    return r;
}

/// Numeric mean certificate through the tail identity
/// E[X] = integral_0^inf S(x) dx - integral_{-inf}^0 F(x) dx, evaluated on a
/// truncated window.  A finite window is enough for the families that use it;
/// the tolerance leaves room for the dropped tail.
void moreAddMeanTailCheck(Result& r,
                          const std::function<double(double)>& survival,
                          const std::function<double(double)>& cdf,
                          double rightEdge, double leftEdge, double mean) {
    double total = 0.0;
    if (rightEdge > 0.0)
        total += quadratureAdaptive(survival, 0.0, rightEdge, 1e-11);
    if (leftEdge < 0.0)
        total -= quadratureAdaptive(cdf, leftEdge, 0.0, 1e-11);
    const bool ok = std::isfinite(total) &&
                    std::fabs(total - mean) <= 1e-7 * (1.0 + std::fabs(mean));
    std::ostringstream out;
    out << "integral S = " << formatNumber(total, 10, 0.0)
        << ", E[X] = " << formatNumber(mean, 10, 0.0);
    addStep(r, "step.title.prob_more_mean_tail", Sym(out.str()),
            "step.note.prob_more_mean_tail");
    addCheck(r, "check.prob_more_mean_tail", ok);
}

// ------------------------------------------------------------- dispatcher
Result moreDistributionsTopic(const TopicRequest& req) {
    Result r = baseResult("prob_more_distributions");
    MoreFamily family;
    MoreTask task;
    if (!moreParseFamily(req.text("family", "exponential"), &family) ||
        !moreParseTask(req.text("task", "density"), &task))
        return codedFailure("bad_arguments");
    if (task == MoreTask::Relations) return moreRelationsTopic(r, req);
    if (family == MoreFamily::Multinomial)
        return moreMultinomialTopic(req, task);
    if (family == MoreFamily::BivariateNormal)
        return moreBivariateNormalTopic(req, task);
    return moreUnivariateTopic(r, req, family, task);
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
