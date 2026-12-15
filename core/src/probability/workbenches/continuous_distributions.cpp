// Infinit Lab — discrete mathematics and probability workbenches: continuous_distributions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// -------------------------------------------------- continuous distributions
Result continuousAnswer(Result& r, double value, const std::string& latex,
                        bool isProbability) {
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    addStep(r, "step.title.evaluate_the_expression", Sym(latex),
            "step.note.no_elementary_closed_form");
    answerNumeric(r, value, latex + " \\approx " + formatNumber(value, 10, 0.0));
    if (isProbability) {
        addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    } else {
        addCheck(r, "check.definition_applies", true);
    }
    return r;
}

bool parseContinuousKind(const std::string& text, ContinuousKind* out) {
    if (text == "pdf") {
        *out = ContinuousKind::Pdf;
        return true;
    }
    if (text == "cdf") {
        *out = ContinuousKind::Cdf;
        return true;
    }
    if (text == "quantile") {
        *out = ContinuousKind::Quantile;
        return true;
    }
    if (text == "survival") {
        *out = ContinuousKind::Survival;
        return true;
    }
    if (text == "mean") {
        *out = ContinuousKind::Mean;
        return true;
    }
    if (text == "variance") {
        *out = ContinuousKind::Variance;
        return true;
    }
    if (text == "mgf") {
        *out = ContinuousKind::Mgf;
        return true;
    }
    if (text == "interval") {
        *out = ContinuousKind::Interval;
        return true;
    }
    return false;
}

/// A quantile is only defined on the open unit interval; at the ends the
/// answer would be a limit (0, infinity or the support edge), not a number.
bool continuousInputValid(ContinuousKind kind, double x) {
    return kind != ContinuousKind::Quantile || (x > 0.0 && x < 1.0);
}

Result continuousKindAnswer(Result& r, ContinuousKind kind, double pdf,
                            double cdf, double quantile,
                            const std::string& pdfLatex,
                            const std::string& cdfLatex,
                            const std::string& quantileLatex) {
    switch (kind) {
    case ContinuousKind::Pdf:
        return continuousAnswer(r, pdf, pdfLatex, false);
    case ContinuousKind::Cdf:
        return continuousAnswer(r, cdf, cdfLatex, true);
    case ContinuousKind::Quantile:
        return continuousAnswer(r, quantile, quantileLatex, false);
    default:
        return codedFailure("bad_arguments");
    }
}

/// Survival, moments, the MGF and an interval probability share one shape:
/// they reduce to a CDF difference or a closed-form value.  `mgf` is empty when
/// the law has no MGF (Student t and F); a non-finite value means the MGF
/// diverges at that t (gamma at t >= rate, chi-square at t >= 1/2).
Result continuousExtraAnswer(Result& r, const TopicRequest& req,
                             ContinuousKind kind, double x, double mean,
                             double variance,
                             const std::function<double(double)>& cdf,
                             const std::function<double(double)>& mgf,
                             const std::string& at) {
    switch (kind) {
    case ContinuousKind::Survival:
        return continuousAnswer(r, 1.0 - cdf(x),
                                "P(X > " + at + ")", true);
    case ContinuousKind::Mean:
        return continuousAnswer(r, mean, "E[X]", false);
    case ContinuousKind::Variance:
        return continuousAnswer(r, variance, "\\operatorname{Var}(X)", false);
    case ContinuousKind::Mgf: {
        if (!mgf) return codedFailure("prob.mgf_does_not_exist");
        const double t = req.number("t", 0.1);
        if (!std::isfinite(t)) return codedFailure("bad_arguments");
        const double value = mgf(t);
        if (!std::isfinite(value)) return codedFailure("prob.mgf_diverges");
        return continuousAnswer(r, value,
                                "M_X(" + continuousArg(t) + ")", false);
    }
    case ContinuousKind::Interval: {
        const double a = req.number("lower", 0.0);
        const double b = req.number("upper", 1.0);
        if (!std::isfinite(a) || !std::isfinite(b) || !(a < b))
            return codedFailure("bad_arguments");
        return continuousAnswer(r, cdf(b) - cdf(a),
                                "P(" + continuousArg(a) + " < X < " +
                                    continuousArg(b) + ")",
                                true);
    }
    default:
        return codedFailure("bad_arguments");
    }
}

std::string continuousArg(double x) { return formatNumber(x, 6, 0.0); }

Result normalTopic(const TopicRequest& req) {
    Result r = baseResult("prob_normal");
    const double x = req.number("x", 1.0);
    const double mu = req.number("mu", 0.0);
    const double sigma = req.number("sigma", 1.0);
    if (!std::isfinite(x) || !std::isfinite(mu) || !(sigma > 0.0)) {
        return codedFailure("bad_arguments");
    }
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) ||
        !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    if (kind == ContinuousKind::Survival || kind == ContinuousKind::Mean ||
        kind == ContinuousKind::Variance || kind == ContinuousKind::Mgf ||
        kind == ContinuousKind::Interval) {
        return continuousExtraAnswer(
            r, req, kind, x, mu, sigma * sigma,
            [&](double y) {
                return infinit::probability::normalCdf(y, mu, sigma);
            },
            [&](double t) {
                return std::exp(mu * t + 0.5 * sigma * sigma * t * t);
            },
            continuousArg(x));
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::normalPdf(x, mu, sigma),
        infinit::probability::normalCdf(x, mu, sigma),
        infinit::probability::normalQuantile(x, mu, sigma),
        "\\phi_{" + continuousArg(mu) + "," + continuousArg(sigma) + "}(" +
            continuousArg(x) + ")",
        "\\Phi(" + continuousArg(x) + ")",
        "\\Phi^{-1}(" + continuousArg(x) + ")");
}

Result gammaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_gamma");
    const double x = req.number("x", 2.0);
    const double shape = req.number("shape", 3.0);
    const double rate = req.number("rate", 2.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) ||
        !(shape > 0.0) || !(rate > 0.0) || !std::isfinite(x) ||
        !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    // x is the evaluation point, except for a quantile where it is the
    // probability; the same contract as the normal workbench.
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    if (kind == ContinuousKind::Survival || kind == ContinuousKind::Mean ||
        kind == ContinuousKind::Variance || kind == ContinuousKind::Mgf ||
        kind == ContinuousKind::Interval) {
        return continuousExtraAnswer(
            r, req, kind, x, shape / rate, shape / (rate * rate),
            [&](double y) {
                return infinit::probability::gammaCdf(y, shape, rate);
            },
            [&](double t) {
                return t < rate ? std::pow(1.0 - t / rate, -shape)
                                : std::numeric_limits<double>::quiet_NaN();
            },
            at);
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::gammaPdf(x, shape, rate),
        infinit::probability::gammaCdf(x, shape, rate),
        infinit::probability::gammaQuantile(x, shape, rate),
        "f_{" + continuousArg(shape) + "," + continuousArg(rate) + "}(" + at +
            ")",
        "P(X \\le " + at + ")", "F^{-1}(" + at + ")");
}

Result betaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_beta");
    const double x = req.number("x", 0.4);
    const double a = req.number("a", 2.0);
    const double b = req.number("b", 3.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(a > 0.0) ||
        !(b > 0.0) || !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    const std::string at = continuousArg(x);
    if (kind != ContinuousKind::Quantile && (x < 0.0 || x > 1.0))
        return codedFailure("bad_arguments");
    if (kind == ContinuousKind::Survival || kind == ContinuousKind::Mean ||
        kind == ContinuousKind::Variance || kind == ContinuousKind::Mgf ||
        kind == ContinuousKind::Interval) {
        return continuousExtraAnswer(
            r, req, kind, x, a / (a + b),
            a * b / ((a + b) * (a + b) * (a + b + 1.0)),
            [&](double y) { return infinit::probability::betaCdf(y, a, b); },
            [&](double t) {
                return quadratureAdaptive(
                    [&](double y) {
                        return std::exp(t * y) *
                               infinit::probability::betaPdf(y, a, b);
                    },
                    0.0, 1.0);
            },
            at);
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::betaPdf(x, a, b),
        infinit::probability::betaCdf(x, a, b),
        infinit::probability::betaQuantile(x, a, b),
        "f_{" + continuousArg(a) + "," + continuousArg(b) + "}(" + at + ")",
        "P(X \\le " + at + ")", "F^{-1}(" + at + ")");
}

Result chiSquareTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chi2");
    const double x = req.number("x", 3.5);
    const double df = req.number("df", 4.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df > 0.0) ||
        !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    if (kind == ContinuousKind::Survival || kind == ContinuousKind::Mean ||
        kind == ContinuousKind::Variance || kind == ContinuousKind::Mgf ||
        kind == ContinuousKind::Interval) {
        return continuousExtraAnswer(
            r, req, kind, x, df, 2.0 * df,
            [&](double y) {
                return infinit::probability::chiSquareCdf(y, df);
            },
            [&](double t) {
                return t < 0.5 ? std::pow(1.0 - 2.0 * t, -df / 2.0)
                               : std::numeric_limits<double>::quiet_NaN();
            },
            at);
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::chiSquarePdf(x, df),
        infinit::probability::chiSquareCdf(x, df),
        infinit::probability::chiSquareQuantile(x, df),
        "f_{" + continuousArg(df) + "}(" + at + ")",
        "P(\\chi^2_{" + continuousArg(df) + "} \\le " + at + ")",
        "F^{-1}(" + at + ")");
}

Result studentTTopic(const TopicRequest& req) {
    Result r = baseResult("prob_t");
    const double x = req.number("x", 1.5);
    const double df = req.number("df", 10.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df > 0.0) ||
        !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    const std::string at = continuousArg(x);
    if (kind == ContinuousKind::Mean && !(df > 1.0))
        return codedFailure("prob.moment_undefined");
    if (kind == ContinuousKind::Variance && !(df > 2.0))
        return codedFailure("prob.moment_undefined");
    if (kind == ContinuousKind::Survival || kind == ContinuousKind::Mean ||
        kind == ContinuousKind::Variance || kind == ContinuousKind::Mgf ||
        kind == ContinuousKind::Interval) {
        return continuousExtraAnswer(
            r, req, kind, x, 0.0, df / (df - 2.0),
            [&](double y) {
                return infinit::probability::studentTCdf(y, df);
            },
            {},
            at);
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::studentTPdf(x, df),
        infinit::probability::studentTCdf(x, df),
        infinit::probability::studentTQuantile(x, df),
        "f_{" + continuousArg(df) + "}(" + at + ")",
        "P(t_{" + continuousArg(df) + "} \\le " + at + ")",
        "F^{-1}(" + at + ")");
}

Result fTopic(const TopicRequest& req) {
    Result r = baseResult("prob_f");
    const double x = req.number("x", 2.0);
    const double df1 = req.number("df1", 5.0);
    const double df2 = req.number("df2", 10.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df1 > 0.0) ||
        !(df2 > 0.0) || !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    if (kind == ContinuousKind::Mean && !(df2 > 2.0))
        return codedFailure("prob.moment_undefined");
    if (kind == ContinuousKind::Variance && !(df2 > 4.0))
        return codedFailure("prob.moment_undefined");
    if (kind == ContinuousKind::Survival || kind == ContinuousKind::Mean ||
        kind == ContinuousKind::Variance || kind == ContinuousKind::Mgf ||
        kind == ContinuousKind::Interval) {
        return continuousExtraAnswer(
            r, req, kind, x, df2 / (df2 - 2.0),
            2.0 * df2 * df2 * (df1 + df2 - 2.0) /
                (df1 * (df2 - 2.0) * (df2 - 2.0) * (df2 - 4.0)),
            [&](double y) {
                return infinit::probability::fCdf(y, df1, df2);
            },
            {},
            at);
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::fPdf(x, df1, df2),
        infinit::probability::fCdf(x, df1, df2),
        infinit::probability::fQuantile(x, df1, df2),
        "f_{" + continuousArg(df1) + "," + continuousArg(df2) + "}(" + at + ")",
        "P(F_{" + continuousArg(df1) + "," + continuousArg(df2) + "} \\le " +
            at + ")",
        "F^{-1}(" + at + ")");
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
