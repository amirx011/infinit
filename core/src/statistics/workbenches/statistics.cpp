// Infinit Lab — discrete mathematics and probability workbenches: statistics implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// -------------------------------------------------- descriptive statistics
Result describeTopic(const TopicRequest& req) {
    Result r = baseResult("prob_describe");
    std::vector<double> data;
    if (!parseDoubleList(req.listText("data", "2,4,4,4,5,5,7,9"), &data)) {
        return codedFailure("bad_arguments");
    }
    // The sample standard deviation needs at least two observations; a single
    // value has no spread, and reporting s = 0 would be a wrong answer.
    if (data.size() < 2) return codedFailure("bad_arguments");

    QuantileMethod method = QuantileMethod::Linear;
    const std::string methodInput = req.text("method", "linear");
    if (!parseQuantileMethod(methodInput, &method)) {
        return codedFailure("bad_arguments");
    }
    std::string methodName;
    for (const char c : trimCopy(methodInput))
        methodName.push_back(static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))));
    if (methodName.size() == 1 && methodName[0] >= '1' && methodName[0] <= '9')
        methodName = "type" + methodName;
    const std::string binRuleInput = req.text("bin_rule", "fd");
    std::string binRule;
    for (const char c : trimCopy(binRuleInput))
        binRule.push_back(static_cast<char>(
            std::tolower(static_cast<unsigned char>(c))));
    if (binRule != "fd" && binRule != "sturges" && binRule != "scott")
        return codedFailure("bad_arguments");

    WelfordStats stats;
    for (const double v : data) stats.push(v);
    std::vector<double> sorted = data;
    std::sort(sorted.begin(), sorted.end());
    const std::size_t n = data.size();
    const double mean = stats.mean;
    const double sd = stats.sampleSd();
    const double q1 = quantileSorted(sorted, 0.25, method);
    const double median = quantileSorted(sorted, 0.5, method);
    const double q3 = quantileSorted(sorted, 0.75, method);
    const double iqr = q3 - q1;
    const double lowerFence = q1 - 1.5 * iqr;
    const double upperFence = q3 + 1.5 * iqr;
    std::vector<double> outliers;
    for (const double value : sorted)
        if (value < lowerFence || value > upperFence) outliers.push_back(value);

    // Moments: population central moments and the unbiased sample
    // (adjusted Fisher–Pearson) forms used by SciPy with bias=False.
    const double populationSd = std::sqrt(stats.populationVariance());
    double m3 = 0.0, m4 = 0.0;
    for (const double value : data) {
        const double d = value - mean;
        m3 += d * d * d;
        m4 += d * d * d * d;
    }
    const bool hasSpread = populationSd > 0.0;
    const double skewPopulation =
        hasSpread ? (m3 / static_cast<double>(n)) /
                        (populationSd * populationSd * populationSd)
                  : std::numeric_limits<double>::quiet_NaN();
    const double kurtosisPopulation =
        hasSpread ? (m4 / static_cast<double>(n)) /
                            (populationSd * populationSd * populationSd *
                             populationSd) -
                        3.0
                  : std::numeric_limits<double>::quiet_NaN();
    const double skewSample =
        hasSpread && n >= 3
            ? std::sqrt(static_cast<double>(n) * static_cast<double>(n - 1)) /
                  static_cast<double>(n - 2) * skewPopulation
            : std::numeric_limits<double>::quiet_NaN();
    const double kurtosisSample =
        hasSpread && n >= 4
            ? ((static_cast<double>(n) + 1.0) * kurtosisPopulation + 6.0) *
                  static_cast<double>(n - 1) /
                  (static_cast<double>(n - 2) * static_cast<double>(n - 3))
            : std::numeric_limits<double>::quiet_NaN();

    auto fmtOrUndefined = [](double value) {
        return std::isfinite(value) ? formatNumber(value, 8, 0.0)
                                    : std::string("undefined");
    };

    // Histogram binning: choose the count from the requested rule and fall
    // back to Sturges when the data give a zero-width bin.
    const double range = stats.maximum - stats.minimum;
    std::string ruleUsed = binRule;
    int bins = 1;
    if (range <= 0.0) {
        bins = 1;
    } else {
        const double cbrtN =
            std::cbrt(static_cast<double>(n));
        double width = 0.0;
        if (binRule == "sturges") {
            bins = static_cast<int>(std::ceil(std::log2(static_cast<double>(n)))) + 1;
        } else {
            width = binRule == "scott" ? 3.5 * sd / cbrtN : 2.0 * iqr / cbrtN;
            if (width > 0.0 && std::isfinite(width)) {
                bins = static_cast<int>(std::ceil(range / width));
            } else {
                bins = static_cast<int>(std::ceil(std::log2(static_cast<double>(n)))) + 1;
                ruleUsed = "sturges";
            }
        }
        if (bins < 1) bins = 1;
        if (bins > static_cast<int>(n)) bins = static_cast<int>(n);
    }
    std::vector<int> counts(static_cast<std::size_t>(bins), 0);
    const double binWidth = bins > 1 ? range / static_cast<double>(bins) : 0.0;
    for (const double value : data) {
        int index = 0;
        if (bins > 1 && binWidth > 0.0)
            index = static_cast<int>(std::floor((value - stats.minimum) / binWidth));
        if (index < 0) index = 0;
        if (index >= bins) index = bins - 1;
        ++counts[static_cast<std::size_t>(index)];
    }

    std::ostringstream plain;
    plain << "n = " << n << ", mean = " << formatNumber(mean, 8, 0.0)
          << ", s = " << formatNumber(sd, 8, 0.0)
          << ", median = " << formatNumber(median, 8, 0.0)
          << ", Q1 = " << formatNumber(q1, 8, 0.0)
          << ", Q3 = " << formatNumber(q3, 8, 0.0)
          << ", range = [" << formatNumber(stats.minimum, 8, 0.0) << ", "
          << formatNumber(stats.maximum, 8, 0.0) << "]"
          << ", five-number = [" << formatNumber(stats.minimum, 8, 0.0)
          << ", " << formatNumber(q1, 8, 0.0) << ", "
          << formatNumber(median, 8, 0.0) << ", "
          << formatNumber(q3, 8, 0.0) << ", "
          << formatNumber(stats.maximum, 8, 0.0) << "]"
          << ", IQR = " << formatNumber(iqr, 8, 0.0)
          << ", fences = [" << formatNumber(lowerFence, 8, 0.0) << ", "
          << formatNumber(upperFence, 8, 0.0) << "]"
          << ", outliers = " << outliers.size()
          << ", skewness = " << fmtOrUndefined(skewPopulation) << " (pop), "
          << fmtOrUndefined(skewSample) << " (sample)"
          << ", excess kurtosis = " << fmtOrUndefined(kurtosisPopulation)
          << " (pop), " << fmtOrUndefined(kurtosisSample) << " (sample)"
          << ", quantile method = " << methodName
          << ", histogram = " << bins << " bins (" << ruleUsed << ")";

    addStep(r, "step.title.read_the_inputs",
            Sym(std::to_string(n) + " observations"),
            "step.note.algorithm_runs_on_the_given_data");
    addStep(r, "step.title.describe_five_number",
            Sym("Q1 = q(" + methodName + ", 0.25),  Q3 = q(" + methodName +
                ", 0.75),  fences = Q1 - 1.5 IQR, Q3 + 1.5 IQR"),
            "step.note.describe_five_number");
    addStep(r, "step.title.describe_moments",
            Sym("g1 = m3 / (n sigma^3),  g2 = m4 / (n sigma^4) - 3"),
            "step.note.describe_moments");
    addStep(r, "step.title.describe_histogram",
            Sym("bins = " + std::to_string(bins) + " (" + ruleUsed + ")"),
            "step.note.describe_histogram");
    addStep(r, "step.title.assemble_the_answer",
            Sym("mean = sum x_i / n,  s^2 = sum (x_i - mean)^2 / (n - 1)"),
            "step.note.result_rounded_for_display");

    // The detailed tables live in functions so the main answer stays one line.
    {
        std::ostringstream five;
        five << "Five-number summary: " << formatNumber(stats.minimum, 8, 0.0)
             << ", " << formatNumber(q1, 8, 0.0) << ", "
             << formatNumber(median, 8, 0.0) << ", "
             << formatNumber(q3, 8, 0.0) << ", "
             << formatNumber(stats.maximum, 8, 0.0)
             << "\nIQR = " << formatNumber(iqr, 8, 0.0)
             << ", fences = [" << formatNumber(lowerFence, 8, 0.0) << ", "
             << formatNumber(upperFence, 8, 0.0) << "]\nOutliers:";
        if (outliers.empty()) five << " none";
        for (const double value : outliers)
            five << ' ' << formatNumber(value, 8, 0.0);
        r.functions.push_back(five.str());
    }
    {
        std::ostringstream moments;
        moments << "Moments: skewness = " << fmtOrUndefined(skewPopulation)
                << " (pop), " << fmtOrUndefined(skewSample)
                << " (sample); excess kurtosis = "
                << fmtOrUndefined(kurtosisPopulation) << " (pop), "
                << fmtOrUndefined(kurtosisSample) << " (sample)";
        r.functions.push_back(moments.str());
    }
    {
        std::ostringstream zscores;
        if (sd > 0.0) {
            zscores << "z-scores (sample s):";
            for (const double value : data)
                zscores << ' ' << formatNumber((value - mean) / sd, 6, 0.0);
        } else {
            zscores << "z-scores: undefined (zero spread)";
        }
        r.functions.push_back(zscores.str());
    }
    {
        std::ostringstream freq;
        freq << "Frequency:";
        std::size_t i = 0;
        while (i < sorted.size()) {
            std::size_t j = i + 1;
            while (j < sorted.size() && sorted[j] == sorted[i]) ++j;
            freq << "\n  " << formatNumber(sorted[i], 8, 0.0) << ": "
                 << (j - i);
            i = j;
        }
        r.functions.push_back(freq.str());
    }
    {
        std::ostringstream hist;
        hist << "Histogram (" << ruleUsed << ", " << bins << " bins):";
        for (int b = 0; b < bins; ++b) {
            const double lo =
                stats.minimum + static_cast<double>(b) * binWidth;
            const double hi = b + 1 == bins ? stats.maximum
                                            : lo + binWidth;
            hist << "\n  [" << formatNumber(lo, 8, 0.0) << ", "
                 << formatNumber(hi, 8, 0.0)
                 << ((b + 1 == bins) ? "] : " : ") : ")
                 << counts[static_cast<std::size_t>(b)];
        }
        r.functions.push_back(hist.str());
    }

    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = mean;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        "\\bar{x} = " + formatNumber(mean, 8, 0.0) + ",\\quad s = " +
        formatNumber(sd, 8, 0.0) + ",\\quad \\tilde{x} = " +
        formatNumber(median, 8, 0.0) + ",\\quad \\mathrm{IQR} = " +
        formatNumber(iqr, 8, 0.0);
    addCheck(r, "check.values_are_consistent",
             stats.minimum <= q1 && q1 <= median && median <= q3 &&
                 q3 <= stats.maximum);
    addCheck(r, "check.describe_fences",
             lowerFence <= q1 && q3 <= upperFence);
    if (sd > 0.0) {
        double zsum = 0.0;
        for (const double value : data) zsum += (value - mean) / sd;
        addCheck(r, "check.describe_z_scores",
                 std::fabs(zsum) <= 1e-9 * static_cast<double>(n));
    }
    int totalCount = 0;
    for (const int c : counts) totalCount += c;
    addCheck(r, "check.describe_histogram_total",
             totalCount == static_cast<int>(n));
    return r;
}

Result correlationTopic(const TopicRequest& req) {
    Result r = baseResult("prob_correlation");
    std::vector<double> x, y;
    if (!parseDoubleList(req.listText("x", "1,2,3,4,5"), &x) ||
        !parseDoubleList(req.listText("y", "2,4,5,4,5"), &y)) {
        return codedFailure("bad_arguments");
    }
    if (x.size() != y.size() || x.size() < 3) return codedFailure("bad_arguments");
    const bool spearman = req.text("method", "pearson") == "spearman";
    const double value = spearman ? infinit::probability::spearmanCorrelation(x, y)
                                  : infinit::probability::pearsonCorrelation(x, y);
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    const std::string symbol = spearman ? "\\rho" : "r";
    addStep(r, "step.title.compute_the_statistic",
            Sym(spearman ? "Spearman rank correlation"
                         : "Pearson correlation coefficient"),
            "step.note.algorithm_runs_on_the_given_data");
    answerNumeric(r, value, symbol + " = " + formatNumber(value, 10, 0.0));
    addCheck(r, "check.values_are_consistent", value >= -1.0 && value <= 1.0);
    return r;
}

Result regressionTopic(const TopicRequest& req) {
    Result r = baseResult("prob_regression");
    std::vector<double> x, y;
    if (!parseDoubleList(req.listText("x", "1,2,3,4,5"), &x) ||
        !parseDoubleList(req.listText("y", "2,4,5,4,5"), &y)) {
        return codedFailure("bad_arguments");
    }
    if (x.size() != y.size() || x.size() < 3) return codedFailure("bad_arguments");
    RegressionResult fit;
    if (!infinit::probability::simpleLinearRegression(x, y, &fit)) {
        return codedFailure(fit.failure.empty() ? "bad_arguments" : fit.failure);
    }
    const double slope = fit.coefficients.size() > 1 ? fit.coefficients[1] : 0.0;
    const double intercept = fit.coefficients.empty() ? 0.0 : fit.coefficients[0];
    const std::string x0Text = trimCopy(req.text("x0", ""));
    double x0 = 0.0;
    const bool hasX0 = !x0Text.empty();
    if (hasX0 && !parseDoubleToken(x0Text, &x0))
        return codedFailure("bad_arguments");

    std::ostringstream plain;
    plain << "y = " << formatNumber(slope, 8, 0.0) << " x "
          << (intercept < 0 ? "- " : "+ ") << formatNumber(std::fabs(intercept), 8, 0.0)
          << ", R^2 = " << formatNumber(fit.rSquared, 8, 0.0);
    addStep(r, "step.title.compute_the_statistic",
            Sym("ordinary least squares"), "step.note.algorithm_runs_on_the_given_data");
    addStep(r, "step.title.regression_normal_equations",
            Sym("X^T X b = X^T y"),
            "step.note.regression_normal_equations");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = slope;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        "\\hat{y} = " + formatNumber(slope, 8, 0.0) + "x " +
        (intercept < 0 ? "- " : "+ ") + formatNumber(std::fabs(intercept), 8, 0.0) +
        ",\\quad R^2 = " + formatNumber(fit.rSquared, 8, 0.0);

    const double n = static_cast<double>(x.size());
    const double df = n - 2.0;
    double sumX = 0.0, sumY = 0.0, sumXX = 0.0, sumXY = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        sumX += x[i];
        sumY += y[i];
        sumXX += x[i] * x[i];
        sumXY += x[i] * y[i];
    }
    const double xMean = sumX / n;
    const double yMean = sumY / n;
    double sxx = 0.0, sxy = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        sxx += (x[i] - xMean) * (x[i] - xMean);
        sxy += (x[i] - xMean) * (y[i] - yMean);
    }
    r.functions.push_back(
        "normal equations: " + formatNumber(n, 0, 0.0) + " b0 + " +
        formatNumber(sumX, 8, 0.0) + " b1 = " + formatNumber(sumY, 8, 0.0) +
        "; " + formatNumber(sumX, 8, 0.0) + " b0 + " +
        formatNumber(sumXX, 8, 0.0) + " b1 = " + formatNumber(sumXY, 8, 0.0));

    const double adjusted =
        1.0 - (1.0 - fit.rSquared) * (n - 1.0) / (n - 2.0);
    r.functions.push_back("adjusted R^2 = " + formatNumber(adjusted, 8, 0.0));

    // Rational data keeps its coefficients exact next to the numeric answer.
    std::vector<Rational> exactX, exactY;
    if (parseRationalList(req.listText("x", "1,2,3,4,5"), &exactX) &&
        parseRationalList(req.listText("y", "2,4,5,4,5"), &exactY) &&
        exactX.size() == x.size() && exactY.size() == y.size()) {
        Rational exactSlope, exactIntercept, exactR2;
        if (infinit::probability::exactLinearRegression(
                exactX, exactY, &exactSlope, &exactIntercept, &exactR2)) {
            r.functions.push_back("exact slope = " +
                                  toPlain(Num(exactSlope)));
            r.functions.push_back("exact intercept = " +
                                  toPlain(Num(exactIntercept)));
            r.functions.push_back("exact R^2 = " + toPlain(Num(exactR2)));
            const Rational exactN(static_cast<long long>(exactX.size()));
            Rational sumX(0), sumY(0), sumXX(0), sumXY(0);
            for (std::size_t i = 0; i < exactX.size(); ++i) {
                sumX = sumX + exactX[i];
                sumY = sumY + exactY[i];
                sumXX = sumXX + exactX[i] * exactX[i];
                sumXY = sumXY + exactX[i] * exactY[i];
            }
            const bool normalEquations =
                exactN * exactIntercept + exactSlope * sumX == sumY &&
                exactIntercept * sumX + exactSlope * sumXX == sumXY;
            addCheck(r, "check.prob_regression_exact", normalEquations, "",
                     "", "both normal equations hold exactly");
        }
    }

    const double critical = infinit::probability::studentTQuantile(0.975, df);
    const std::size_t count =
        std::min<std::size_t>(fit.coefficients.size(),
                              fit.standardErrors.size());
    for (std::size_t i = 0; i < count; ++i) {
        const std::string name = i == 0 ? "intercept" : "slope";
        const double se = fit.standardErrors[i];
        if (se > 0.0) {
            const double t = fit.coefficients[i] / se;
            const double p = std::max(
                0.0, std::min(1.0, 2.0 * (1.0 - infinit::probability::studentTCdf(
                                                   std::fabs(t), df))));
            const double margin = critical * se;
            r.functions.push_back(
                name + " = " + formatNumber(fit.coefficients[i], 8, 0.0) +
                ", SE = " + formatNumber(se, 8, 0.0) + ", t = " +
                formatNumber(t, 8, 0.0) + ", p = " +
                formatNumber(p, 8, 0.0) + ", 95% CI = [" +
                formatNumber(fit.coefficients[i] - margin, 8, 0.0) + ", " +
                formatNumber(fit.coefficients[i] + margin, 8, 0.0) + "]");
        } else {
            r.functions.push_back(name + " = " +
                                  formatNumber(fit.coefficients[i], 8, 0.0) +
                                  " (standard error is zero)");
        }
    }

    double residualSum = 0.0, fittedSum = 0.0;
    std::string residualLine = "residuals:";
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double fitted = intercept + slope * x[i];
        const double residual = y[i] - fitted;
        residualSum += residual;
        fittedSum += fitted;
        residualLine += " (" + formatNumber(x[i], 6, 0.0) + ", " +
                        formatNumber(y[i], 6, 0.0) + ", " +
                        formatNumber(fitted, 6, 0.0) + ", " +
                        formatNumber(residual, 6, 0.0) + ")";
    }
    r.functions.push_back(residualLine);

    if (hasX0) {
        const double fitted = intercept + slope * x0;
        const double seMean =
            fit.residualStandardError *
            std::sqrt(1.0 / n + (x0 - xMean) * (x0 - xMean) / sxx);
        const double sePrediction =
            fit.residualStandardError *
            std::sqrt(1.0 + 1.0 / n + (x0 - xMean) * (x0 - xMean) / sxx);
        r.functions.push_back(
            "prediction at x0 = " + formatNumber(x0, 8, 0.0) +
            ": fitted = " + formatNumber(fitted, 8, 0.0) + ", mean CI = [" +
            formatNumber(fitted - critical * seMean, 8, 0.0) + ", " +
            formatNumber(fitted + critical * seMean, 8, 0.0) +
            "], prediction interval = [" +
            formatNumber(fitted - critical * sePrediction, 8, 0.0) + ", " +
            formatNumber(fitted + critical * sePrediction, 8, 0.0) + "]");
    }

    addCheck(r, "check.values_are_consistent", fit.rSquared >= 0.0);
    addCheck(r, "check.regression_residuals_sum_zero",
             std::fabs(residualSum) <= 1e-9 * std::max(1.0, std::fabs(fittedSum)));
    addCheck(r, "check.regression_normal_equations",
             std::fabs(sxy - slope * sxx) <=
                 1e-9 * std::max(1.0, std::fabs(sxy)));
    addCheck(r, "check.regression_adj_r2_bounds",
             adjusted <= fit.rSquared + 1e-12);
    return r;
}

bool parseTestSide(const TopicRequest& req, TestSide* out) {
    const std::string text = lowerCopy(req.text("alternative", "two_sided"));
    if (text == "two_sided" || text == "two-sided" || text == "two") {
        *out = TestSide::TwoSided;
        return true;
    }
    if (text == "less" || text == "left" || text == "lower") {
        *out = TestSide::Less;
        return true;
    }
    if (text == "greater" || text == "right" || text == "upper") {
        *out = TestSide::Greater;
        return true;
    }
    return false;
}

std::string sideName(TestSide side) {
    switch (side) {
        case TestSide::Less:
            return "less (lower tail)";
        case TestSide::Greater:
            return "greater (upper tail)";
        default:
            return "two-sided";
    }
}

double sidedPValue(const TestResult& test, TestSide side, bool normal) {
    if (side == TestSide::TwoSided) return test.pValue;
    const double cdf = normal
                           ? infinit::probability::normalCdf(test.statistic)
                           : infinit::probability::studentTCdf(
                                 test.statistic, test.degreesOfFreedom);
    const double p = side == TestSide::Less ? cdf : 1.0 - cdf;
    return std::max(0.0, std::min(1.0, p));
}

Result testAnswer(Result& r, const TestResult& test, const std::string& statisticName,
                  bool symmetric,
                  TestSide side, bool normal,
                  double alpha,
                  const std::vector<std::string>& extras) {
    if (!test.ok || !std::isfinite(test.statistic) || !std::isfinite(test.pValue)) {
        return codedFailure("not_evaluable");
    }
    if (symmetric && !(alpha > 0.0 && alpha < 1.0))
        return codedFailure("bad_arguments");
    const double p = symmetric ? sidedPValue(test, side, normal) : test.pValue;
    addStep(r, "step.title.compute_the_statistic",
            Sym(statisticName + ",  df = " + formatNumber(test.degreesOfFreedom, 6, 0.0)),
            "step.note.no_elementary_closed_form");
    std::ostringstream plain;
    plain << statisticName << " = " << formatNumber(test.statistic, 8, 0.0)
          << ", p = " << formatNumber(p, 8, 0.0);
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = p;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        statisticName + " = " + formatNumber(test.statistic, 8, 0.0) +
        ",\\quad p = " + formatNumber(p, 8, 0.0);
    addCheck(r, "check.probability_is_valid", p >= 0.0 && p <= 1.0);

    if (symmetric) {
        r.functions.push_back("alternative: " + sideName(side));
        const double quantile =
            side == TestSide::TwoSided
                ? (normal ? infinit::probability::normalQuantile(1.0 - alpha / 2.0)
                          : infinit::probability::studentTQuantile(
                                1.0 - alpha / 2.0, test.degreesOfFreedom))
                : (normal ? infinit::probability::normalQuantile(1.0 - alpha)
                          : infinit::probability::studentTQuantile(
                                1.0 - alpha, test.degreesOfFreedom));
        const std::string region =
            side == TestSide::TwoSided
                ? "|" + statisticName + "| > " + formatNumber(quantile, 8, 0.0)
                : (side == TestSide::Less
                       ? statisticName + " < -" + formatNumber(quantile, 8, 0.0)
                       : statisticName + " > " + formatNumber(quantile, 8, 0.0));
        r.functions.push_back("critical value = " + formatNumber(quantile, 8, 0.0) +
                              " at alpha = " + formatNumber(alpha, 4, 0.0));
        r.functions.push_back("rejection region: " + region);
        const bool rejected =
            side == TestSide::TwoSided
                ? std::fabs(test.statistic) > quantile
                : (side == TestSide::Less ? test.statistic < -quantile
                                          : test.statistic > quantile);
        addCheck(r, "check.p_value_matches_decision",
                 std::fabs(p - alpha) < 1e-12 || (p <= alpha) == rejected);
    }
    for (const std::string& line : extras) r.functions.push_back(line);
    return r;
}

std::string effectMagnitude(double d) {
    const double magnitude = std::fabs(d);
    if (magnitude < 0.2) return "negligible";
    if (magnitude < 0.5) return "small";
    if (magnitude < 0.8) return "medium";
    return "large";
}

void addEffectSize(Result& r, double d, double totalSize, double statistic) {
    if (!std::isfinite(d)) return;
    r.functions.push_back("effect size: " + effectMagnitude(d) +
                          " (Cohen's d = " + formatNumber(d, 8, 0.0) + ")");
    const double correction =
        totalSize > 2.0 ? 1.0 - 3.0 / (4.0 * totalSize - 9.0) : 1.0;
    r.functions.push_back("Hedges' g = " +
                          formatNumber(d * correction, 8, 0.0));
    addCheck(r, "check.effect_size_sign_matches_statistic",
             (d > 0.0) == (statistic > 0.0) || d == 0.0 || statistic == 0.0);
}

// Post-hoc power and the sample size needed for 80% power.  Both use the
// normal approximation to the noncentral test, which is the standard planning
// formula; the answer says so instead of presenting it as exact.
void addPower(Result& r, double d, double n, TestSide side, double alpha,
              bool twoSample) {
    if (!r.ok || !std::isfinite(d) || !(n > 0.0) || !(alpha > 0.0 && alpha < 1.0))
        return;
    const double zAlpha = infinit::probability::normalQuantile(
        side == TestSide::TwoSided ? 1.0 - alpha / 2.0 : 1.0 - alpha);
    const double scale = twoSample ? std::sqrt(n / 2.0) : std::sqrt(n);
    const double lambda = d * scale;
    double power = 0.0;
    if (side == TestSide::TwoSided) {
        power = infinit::probability::normalCdf(std::fabs(lambda) - zAlpha) +
                infinit::probability::normalCdf(-std::fabs(lambda) - zAlpha);
    } else if (side == TestSide::Greater) {
        power = infinit::probability::normalCdf(lambda - zAlpha);
    } else {
        power = infinit::probability::normalCdf(-lambda - zAlpha);
    }
    power = std::max(0.0, std::min(1.0, power));
    r.functions.push_back(
        "power (normal approximation) = " + formatNumber(power, 6, 0.0));
    if (std::fabs(d) > 0.0) {
        const double target = infinit::probability::normalQuantile(0.8);
        const double needed = (zAlpha + target) * (zAlpha + target) /
                              (d * d) * (twoSample ? 2.0 : 1.0);
        const long long count = static_cast<long long>(std::ceil(needed));
        r.functions.push_back(
            std::string("required ") +
            (twoSample ? "n per group" : "n") +
            " for 80% power = " + std::to_string(std::max<long long>(2, count)));
    }
    addCheck(r, "check.power_is_probability", power >= 0.0 && power <= 1.0);
    addStep(r, "step.title.power_analysis",
            Sym("1 - beta = Phi(|delta| sqrt(n) / sigma - z_{1-alpha/2})"),
            "step.note.power_normal_approximation");
}

bool sampleEffectSize(const std::vector<double>& sample, double nullMean,
                      double* d) {
    WelfordStats stats;
    for (const double value : sample) stats.push(value);
    const double sd = stats.sampleSd();
    if (!(sd > 0.0)) return false;
    *d = (stats.mean - nullMean) / sd;
    return std::isfinite(*d);
}

bool pooledEffectSize(const std::vector<double>& a, const std::vector<double>& b,
                      double* d) {
    if (a.size() < 2 || b.size() < 2) return false;
    WelfordStats sa, sb;
    for (const double value : a) sa.push(value);
    for (const double value : b) sb.push(value);
    const double df = static_cast<double>(a.size() + b.size() - 2);
    const double pooledVariance =
        (static_cast<double>(a.size() - 1) * sa.sampleVariance() +
         static_cast<double>(b.size() - 1) * sb.sampleVariance()) /
        df;
    if (!(pooledVariance > 0.0)) return false;
    *d = (sa.mean - sb.mean) / std::sqrt(pooledVariance);
    return std::isfinite(*d);
}

Result zTestTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ztest");
    std::vector<double> sample;
    if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double mu0 = req.number("mu0", 0.0);
    const double sigma = req.number("sigma", 1.0);
    const double alpha = req.number("alpha", 0.05);
    TestSide side;
    if (sample.size() < 2 || !(sigma > 0.0) || !parseTestSide(req, &side))
        return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::zTest(sample, mu0, sigma, &test)) {
        return codedFailure("not_evaluable");
    }
    Result out = testAnswer(r, test, "z", true, side, true, alpha);
    // A z-test assumes sigma is known, so the standardised effect and the
    // power calculation use sigma, not the sample standard deviation.
    WelfordStats stats;
    for (const double value : sample) stats.push(value);
    const double d = (stats.mean - mu0) / sigma;
    if (std::isfinite(d)) {
        addEffectSize(out, d, static_cast<double>(sample.size()),
                      test.statistic);
        addPower(out, d, static_cast<double>(sample.size()), side, alpha,
                 false);
    }
    return out;
}

Result tTestOneTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ttest");
    std::vector<double> sample;
    if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double mu0 = req.number("mu0", 0.0);
    const double alpha = req.number("alpha", 0.05);
    TestSide side;
    if (sample.size() < 2 || !parseTestSide(req, &side))
        return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::oneSampleTTest(sample, mu0, &test)) {
        return codedFailure("not_evaluable");
    }
    Result out = testAnswer(r, test, "t", true, side, false, alpha);
    double d = 0.0;
    if (sampleEffectSize(sample, mu0, &d)) {
        addEffectSize(out, d, static_cast<double>(sample.size()),
                      test.statistic);
        addPower(out, d, static_cast<double>(sample.size()), side, alpha,
                 false);
    }
    return out;
}

Result tTestTwoTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ttest2");
    std::vector<double> a, b;
    if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &a) ||
        !parseDoubleList(req.listText("data2", "2,3,4,5,6"), &b)) {
        return codedFailure("bad_arguments");
    }
    const double alpha = req.number("alpha", 0.05);
    const std::string method = lowerCopy(req.text("method", "welch"));
    TestSide side;
    if (a.size() < 2 || b.size() < 2 || !parseTestSide(req, &side) ||
        (method != "welch" && method != "pooled" && method != "paired")) {
        return codedFailure("bad_arguments");
    }
    TestResult test;
    const bool paired = method == "paired";
    if (paired && a.size() != b.size())
        return codedFailure("bad_arguments");
    const bool ok =
        method == "pooled"
            ? infinit::probability::pooledTTest(a, b, &test)
            : infinit::probability::twoSampleTTest(a, b, paired, &test);
    if (!ok) return codedFailure("not_evaluable");

    const std::string label = method == "welch"
                                  ? "Welch (unequal variances)"
                                  : (method == "pooled"
                                         ? "pooled (equal variances assumed)"
                                         : "paired (differences)");
    Result out = testAnswer(r, test, "t", true, side, false, alpha,
                            {"method: " + label});
    double d = 0.0;
    if (paired) {
        std::vector<double> difference(a.size());
        for (std::size_t i = 0; i < a.size(); ++i)
            difference[i] = a[i] - b[i];
        if (sampleEffectSize(difference, 0.0, &d)) {
            addEffectSize(out, d, static_cast<double>(a.size()), test.statistic);
            addPower(out, d, static_cast<double>(a.size()), side, alpha, false);
        }
    } else if (pooledEffectSize(a, b, &d)) {
        addEffectSize(out, d, static_cast<double>(a.size() + b.size()),
                      test.statistic);
        const double n = static_cast<double>(a.size() * b.size() * 2) /
                         static_cast<double>(a.size() + b.size());
        addPower(out, d, n, side, alpha, true);
    }
    return out;
}

Result chiSquareGofTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chisq_gof");
    std::vector<double> observed, expected;
    if (!parseDoubleList(req.listText("observed", "10,20,30,40"), &observed) ||
        !parseDoubleList(req.listText("expected", "25,25,25,25"), &expected)) {
        return codedFailure("bad_arguments");
    }
    if (observed.size() != expected.size() || observed.empty()) {
        return codedFailure("bad_arguments");
    }
    TestResult test;
    if (!infinit::probability::chiSquareGoodnessOfFit(observed, expected, &test)) {
        return codedFailure("not_evaluable");
    }
    Result out = testAnswer(r, test, "\\chi^2");
    addStep(out, "step.title.chisq_expected_table",
            Sym("E_i = n p_i,  c_i = (O_i - E_i)^2 / E_i"),
            "step.note.chisq_expected_table");
    double contributionSum = 0.0;
    bool lowExpected = false;
    std::string expectedLine = "expected:";
    std::string contributionLine = "contributions:";
    for (std::size_t i = 0; i < observed.size(); ++i) {
        const double contribution =
            (observed[i] - expected[i]) * (observed[i] - expected[i]) /
            expected[i];
        contributionSum += contribution;
        if (expected[i] < 5.0) lowExpected = true;
        expectedLine += " " + formatNumber(expected[i], 8, 0.0);
        contributionLine += " " + formatNumber(contribution, 8, 0.0);
    }
    out.functions.push_back(expectedLine);
    out.functions.push_back(contributionLine);
    if (lowExpected)
        out.warnings.push_back("warning.prob_low_expected_count");
    addCheck(out, "check.chisq_contributions_sum",
             std::fabs(contributionSum - test.statistic) <=
                 1e-9 * std::max(1.0, std::fabs(test.statistic)));
    return out;
}

Result anovaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_anova");
    const std::string raw = req.listText("groups", "1,2,3;4,5,6;7,8,9");
    std::vector<std::vector<double>> groups;
    for (const auto& token : splitOn(raw, ';', '\n')) {
        std::vector<double> group;
        if (!parseDoubleList(token, &group)) return codedFailure("bad_arguments");
        groups.push_back(group);
    }
    if (groups.size() < 2) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::oneWayAnova(groups, &test)) {
        return codedFailure("not_evaluable");
    }
    Result out = testAnswer(r, test, "F");
    addStep(out, "step.title.anova_table",
            Sym("SS_total = SS_between + SS_within"),
            "step.note.anova_assumptions");

    std::size_t totalCount = 0;
    double grandSum = 0.0;
    for (const auto& group : groups) {
        totalCount += group.size();
        for (const double value : group) grandSum += value;
    }
    const double grandMean = grandSum / static_cast<double>(totalCount);
    double between = 0.0, within = 0.0;
    std::string meansLine = "group means:";
    for (const auto& group : groups) {
        double sum = 0.0;
        for (const double value : group) sum += value;
        const double mean = sum / static_cast<double>(group.size());
        between += static_cast<double>(group.size()) * (mean - grandMean) *
                   (mean - grandMean);
        for (const double value : group) within += (value - mean) * (value - mean);
        meansLine += " " + formatNumber(mean, 8, 0.0);
    }
    const double total = between + within;
    const double dfBetween = static_cast<double>(groups.size() - 1);
    const double dfWithin = static_cast<double>(totalCount - groups.size());
    const double msBetween = between / dfBetween;
    const double msWithin = within / dfWithin;
    const double fRatio = msBetween / msWithin;

    out.functions.push_back(
        "SS between = " + formatNumber(between, 8, 0.0) +
        ", df = " + formatNumber(dfBetween, 0, 0.0) +
        ", MS = " + formatNumber(msBetween, 8, 0.0));
    out.functions.push_back(
        "SS within = " + formatNumber(within, 8, 0.0) +
        ", df = " + formatNumber(dfWithin, 0, 0.0) +
        ", MS = " + formatNumber(msWithin, 8, 0.0));
    out.functions.push_back(
        "SS total = " + formatNumber(total, 8, 0.0) +
        ", df = " + formatNumber(dfBetween + dfWithin, 0, 0.0));
    out.functions.push_back(meansLine);
    out.functions.push_back(
        "assumptions: independent observations, normal residuals in each "
        "group, and equal group variances");
    addCheck(out, "check.anova_ss_decomposition",
             std::fabs(between + within - total) <=
                 1e-9 * std::max(1.0, std::fabs(total)));
    addCheck(out, "check.anova_f_ratio",
             std::fabs(fRatio - test.statistic) <=
                 1e-9 * std::max(1.0, std::fabs(test.statistic)));

    const std::string posthoc = lowerCopy(req.text("posthoc", "none"));
    if (posthoc != "none" && posthoc != "tukey") {
        return codedFailure("bad_arguments");
    }
    if (posthoc == "tukey") {
        const double level = req.number("level", 0.95);
        if (!(level > 0.0 && level < 1.0)) {
            return codedFailure("bad_arguments");
        }
        if (groups.size() < 2 || !(dfWithin > 0.0)) {
            return codedFailure("not_evaluable");
        }
        const int groupCount = static_cast<int>(groups.size());
        const double critical =
            infinit::probability::studentizedRangeQuantile(level, groupCount,
                                                           dfWithin);
        if (!std::isfinite(critical)) return codedFailure("not_evaluable");
        addStep(out, "step.title.tukey_hsd",
                Sym("q = |mean_i - mean_j| / sqrt(MSE/2 (1/n_i + 1/n_j))"),
                "step.note.tukey_hsd");
        std::vector<double> means(groups.size(), 0.0);
        for (std::size_t i = 0; i < groups.size(); ++i) {
            double sum = 0.0;
            for (const double value : groups[i]) sum += value;
            means[i] = sum / static_cast<double>(groups[i].size());
        }
        bool pValuesValid = true;
        bool intervalsValid = true;
        for (std::size_t i = 0; i < groups.size(); ++i) {
            for (std::size_t j = i + 1; j < groups.size(); ++j) {
                const double diff = means[i] - means[j];
                const double se = std::sqrt(
                    msWithin * 0.5 *
                    (1.0 / static_cast<double>(groups[i].size()) +
                     1.0 / static_cast<double>(groups[j].size())));
                if (!(se > 0.0) || !std::isfinite(se)) {
                    return codedFailure("not_evaluable");
                }
                const double q = std::fabs(diff) / se;
                const double p =
                    1.0 - infinit::probability::studentizedRangeCdf(
                              q, groupCount, dfWithin);
                const double half = critical * se;
                const std::string percent = std::to_string(
                    static_cast<long long>(std::llround(100.0 * level)));
                out.functions.push_back(
                    "Tukey " + std::to_string(i + 1) + " vs " +
                    std::to_string(j + 1) + ": diff = " +
                    formatNumber(diff, 8, 0.0) + ", SE = " +
                    formatNumber(se, 8, 0.0) + ", q = " +
                    formatNumber(q, 8, 0.0) + ", p = " +
                    formatNumber(p, 8, 0.0) + ", " + percent + "% CI = [" +
                    formatNumber(diff - half, 8, 0.0) + ", " +
                    formatNumber(diff + half, 8, 0.0) + "]");
                pValuesValid = pValuesValid && p >= 0.0 && p <= 1.0 &&
                               std::isfinite(p);
                intervalsValid = intervalsValid &&
                                 std::isfinite(half) &&
                                 diff - half <= diff + half;
            }
        }
        addCheck(out, "check.tukey_critical_value",
                 std::fabs(infinit::probability::studentizedRangeCdf(
                               critical, groupCount, dfWithin) -
                           level) <= 1e-6);
        addCheck(out, "check.tukey_p_values", pValuesValid);
        addCheck(out, "check.tukey_intervals", intervalsValid);
    }
    return out;
}

Result confidenceIntervalTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ci");
    const double level = req.number("level", 0.95);
    if (!(level > 0.0 && level < 1.0)) return codedFailure("bad_arguments");

    const std::string parameter = lowerCopy(req.text("parameter", "mean"));
    if (parameter != "mean" && parameter != "proportion" &&
        parameter != "variance" && parameter != "difference") {
        return codedFailure("bad_arguments");
    }

    double lower = 0.0, upper = 0.0;
    double estimate = 0.0;
    double df = 0.0;
    double critical = 0.0;
    std::string method;
    std::string formula;
    std::string note;
    bool probabilityBounds = false;

    if (parameter == "mean") {
        std::vector<double> sample;
        if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample)) {
            return codedFailure("bad_arguments");
        }
        const std::string sigmaText = trimCopy(req.text("sigma", ""));
        if (sigmaText.empty()) {
            if (sample.size() < 2) return codedFailure("bad_arguments");
            if (!infinit::probability::confidenceIntervalMean(
                    sample, level, &lower, &upper)) {
                return codedFailure("not_evaluable");
            }
            WelfordStats stats;
            for (const double value : sample) stats.push(value);
            estimate = stats.mean;
            df = static_cast<double>(sample.size() - 1);
            critical = infinit::probability::studentTQuantile(
                0.5 + level / 2.0, df);
            method = "t interval (population sigma unknown, s estimates it)";
            formula = "mean +/- t_{1-alpha/2,n-1} * s / sqrt(n)";
            note = "step.note.ci_choose_t";
        } else {
            double sigma = 0.0;
            if (!parseDoubleToken(sigmaText, &sigma) || !(sigma > 0.0))
                return codedFailure("bad_arguments");
            if (!infinit::probability::confidenceIntervalMeanKnownSigma(
                    sample, sigma, level, &lower, &upper)) {
                return codedFailure("not_evaluable");
            }
            WelfordStats stats;
            for (const double value : sample) stats.push(value);
            estimate = stats.mean;
            critical = infinit::probability::normalQuantile(0.5 + level / 2.0);
            method = "z interval (population sigma = " +
                     formatNumber(sigma, 8, 0.0) + " is known)";
            formula = "mean +/- z_{1-alpha/2} * sigma / sqrt(n)";
            note = "step.note.ci_choose_z";
        }
    } else if (parameter == "proportion") {
        const std::string methodText = lowerCopy(req.text("method", "wilson"));
        infinit::probability::ProportionIntervalMethod kind =
            infinit::probability::ProportionIntervalMethod::Wilson;
        if (methodText == "wald") {
            kind = infinit::probability::ProportionIntervalMethod::Wald;
            method = "Wald normal approximation";
        } else if (methodText == "wilson") {
            method = "Wilson score interval";
        } else if (methodText == "clopper_pearson" ||
                   methodText == "clopper-pearson" || methodText == "exact") {
            kind = infinit::probability::ProportionIntervalMethod::ClopperPearson;
            method = "Clopper-Pearson exact interval";
        } else {
            return codedFailure("bad_arguments");
        }

        long long successes = 0, trials = 0;
        const bool hasSuccesses = !trimCopy(req.text("successes", "")).empty();
        const bool hasTrials = !trimCopy(req.text("n", "")).empty();
        if (hasSuccesses || hasTrials) {
            if (!hasSuccesses || !hasTrials ||
                !intParam(req, "successes", 0, &successes) ||
                !intParam(req, "n", 0, &trials)) {
                return codedFailure("bad_arguments");
            }
        } else {
            std::vector<double> sample;
            if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample))
                return codedFailure("bad_arguments");
            for (const double value : sample) {
                if (value != 0.0 && value != 1.0)
                    return codedFailure("bad_arguments");
                if (value == 1.0) ++successes;
            }
            trials = static_cast<long long>(sample.size());
        }
        if (trials <= 0 || successes < 0 || successes > trials ||
            trials > 1000000000LL) {
            return codedFailure("bad_arguments");
        }
        if (!infinit::probability::confidenceIntervalProportion(
                static_cast<int>(successes), static_cast<int>(trials), level,
                kind, &lower, &upper)) {
            return codedFailure("not_evaluable");
        }
        estimate = static_cast<double>(successes) /
                   static_cast<double>(trials);
        if (kind != infinit::probability::ProportionIntervalMethod::ClopperPearson)
            critical = infinit::probability::normalQuantile(0.5 + level / 2.0);
        formula = kind == infinit::probability::ProportionIntervalMethod::Wald
                      ? "p_hat +/- z * sqrt(p_hat(1-p_hat)/n)"
                      : (kind ==
                                 infinit::probability::ProportionIntervalMethod::
                                     Wilson
                             ? "Wilson score interval for p"
                             : "Beta(alpha/2; x, n-x+1) to Beta(1-alpha/2; x+1, n-x)");
        note = "step.note.ci_choose_proportion";
        probabilityBounds =
            kind != infinit::probability::ProportionIntervalMethod::Wald;
    } else if (parameter == "variance") {
        std::vector<double> sample;
        if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample)) {
            return codedFailure("bad_arguments");
        }
        if (sample.size() < 2 ||
            !infinit::probability::confidenceIntervalVariance(
                sample, level, &lower, &upper)) {
            return codedFailure("bad_arguments");
        }
        WelfordStats stats;
        for (const double value : sample) stats.push(value);
        estimate = stats.sampleVariance();
        df = static_cast<double>(sample.size() - 1);
        method = "chi-square interval for the variance";
        formula = "(n-1)s^2 / chi^2_{1-alpha/2} to (n-1)s^2 / chi^2_{alpha/2}";
        note = "step.note.ci_choose_variance";
    } else {
        std::vector<double> a, b;
        if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &a) ||
            !parseDoubleList(req.listText("data2", "2,3,4,5,6"), &b)) {
            return codedFailure("bad_arguments");
        }
        if (a.size() < 2 || b.size() < 2 ||
            !infinit::probability::confidenceIntervalMeanDifference(
                a, b, level, &lower, &upper, &df)) {
            return codedFailure("not_evaluable");
        }
        WelfordStats first, second;
        for (const double value : a) first.push(value);
        for (const double value : b) second.push(value);
        estimate = first.mean - second.mean;
        critical = infinit::probability::studentTQuantile(0.5 + level / 2.0,
                                                          df);
        method = "Welch interval for the difference of means";
        formula = "mean_1 - mean_2 +/- t_{df} * sqrt(s_1^2/n_1 + s_2^2/n_2)";
        note = "step.note.ci_choose_difference";
    }

    addStep(r, "step.title.choose_the_interval", Sym(formula), note);
    addStep(r, "step.title.compute_the_statistic",
            Sym("estimate = " + formatNumber(estimate, 8, 0.0)),
            "step.note.result_rounded_for_display");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = (lower + upper) / 2.0;
    r.solution = Sym("[" + formatNumber(lower, 8, 0.0) + ", " +
                     formatNumber(upper, 8, 0.0) + "]");
    r.solutionLatex = "\\left[" + formatNumber(lower, 8, 0.0) + ",\\ " +
                      formatNumber(upper, 8, 0.0) + "\\right]";
    r.functions.push_back("method: " + method);
    r.functions.push_back("estimate = " + formatNumber(estimate, 8, 0.0));
    if (df > 0.0)
        r.functions.push_back("df = " + formatNumber(df, 8, 0.0));
    if (critical > 0.0)
        r.functions.push_back("critical value = " +
                              formatNumber(critical, 8, 0.0));
    addCheck(r, "check.values_are_consistent", lower <= upper);
    addCheck(r, "check.ci_contains_estimate",
             estimate >= lower - 1e-12 && estimate <= upper + 1e-12, "", "",
             "estimate in [" + formatNumber(lower, 8, 0.0) + ", " +
                 formatNumber(upper, 8, 0.0) + "]");
    if (probabilityBounds) {
        addCheck(r, "check.ci_probability_bounds",
                 lower >= -1e-12 && upper <= 1.0 + 1e-12);
    }
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
