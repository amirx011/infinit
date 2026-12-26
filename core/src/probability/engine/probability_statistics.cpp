// infinit — probability & statistics: descriptive statistics and inference.
// SPDX-License-Identifier: Apache-2.0
#include "probability/engine/internal.hpp"

namespace infinit {
namespace probability {

using ode::Rational;

namespace {

constexpr double kSqrt2 = 1.414213562373095048801688724209698079;

// A statistics routine cannot say anything about a non-finite sample; letting
// a NaN through produces a "successful" NaN result instead of a refusal.
bool allFinite(const std::vector<double>& values) {
    for (double value : values)
        if (!std::isfinite(value)) return false;
    return true;
}

bool allFiniteRows(const std::vector<std::vector<double>>& rows) {
    for (const auto& row : rows)
        if (!allFinite(row)) return false;
    return true;
}

// Overflowing accumulation (1e308 values, for instance) can turn a test that
// the caller believes succeeded into an infinite one.  A refusal is honest.
bool finiteTestResult(const TestResult& result) {
    return std::isfinite(result.statistic) && std::isfinite(result.pValue) &&
           std::isfinite(result.estimate) && std::isfinite(result.standardError);
}

// Tail probabilities computed directly.  `1 - CDF` loses every digit once the
// tail is below the CDF's resolution (chi-square x=100, df=10 gives 0), while
// the continued fractions below stay accurate to the double limit.
double studentTUpperTail(double x, double df) {
    if (!(df > 0.0) || std::isnan(x))
        return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return 0.5;
    const double ib =
        regularizedIncompleteBeta(df / (df + x * x), df / 2.0, 0.5);
    return x > 0.0 ? 0.5 * ib : 1.0 - 0.5 * ib;
}

double fUpperTail(double x, double df1, double df2) {
    if (!(df1 > 0.0) || !(df2 > 0.0) || std::isnan(x))
        return std::numeric_limits<double>::quiet_NaN();
    if (!(x > 0.0)) return 1.0;
    return regularizedIncompleteBeta(df2 / (df2 + df1 * x), df2 / 2.0,
                                     df1 / 2.0);
}

double chiSquareUpperTail(double x, double df) {
    if (!(df > 0.0) || x < 0.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (x == 0.0) return 1.0;
    return detail::regularizedIncompleteGammaUpper(df / 2.0, x / 2.0);
}

// --------------------------------------------------------------- QR / OLS

bool householderLeastSquares(const std::vector<std::vector<double>>& x,
                             const std::vector<double>& y,
                             std::vector<double>* coefficients,
                             std::vector<double>* standardErrors,
                             double* rSquared, double* residualStandardError,
                             std::string* failure) {
    if (failure) failure->clear();
    if (!coefficients || !standardErrors || !rSquared || !residualStandardError)
        return false;
    const std::size_t rows = x.size();
    if (rows == 0 || y.size() != rows) return false;
    const std::size_t cols = x[0].size();
    if (cols == 0 || rows <= cols) return false;
    for (const auto& row : x)
        if (row.size() != cols) return false;

    std::vector<std::vector<double>> a = x;
    std::vector<double> b = y;
    for (std::size_t k = 0; k < cols; ++k) {
        double norm = 0.0;
        for (std::size_t i = k; i < rows; ++i) norm += a[i][k] * a[i][k];
        norm = std::sqrt(norm);
        if (norm < 1e-14) {
            // A zero pivot means the columns are linearly dependent: the
            // design is fully collinear, not merely badly scaled.
            if (failure) *failure = "prob.collinear_design_matrix";
            return false;
        }
        const double alpha = a[k][k] >= 0.0 ? -norm : norm;
        std::vector<double> v(rows - k, 0.0);
        for (std::size_t i = k; i < rows; ++i) v[i - k] = a[i][k];
        v[0] -= alpha;
        double vnorm = 0.0;
        for (double value : v) vnorm += value * value;
        if (vnorm < 1e-30) {
            if (failure) *failure = "prob.collinear_design_matrix";
            return false;
        }
        for (std::size_t j = k; j < cols; ++j) {
            double dot = 0.0;
            for (std::size_t i = k; i < rows; ++i) dot += a[i][j] * v[i - k];
            const double factor = 2.0 * dot / vnorm;
            for (std::size_t i = k; i < rows; ++i)
                a[i][j] -= factor * v[i - k];
        }
        double dot = 0.0;
        for (std::size_t i = k; i < rows; ++i) dot += b[i] * v[i - k];
        const double factor = 2.0 * dot / vnorm;
        for (std::size_t i = k; i < rows; ++i) b[i] -= factor * v[i - k];
        a[k][k] = alpha;
        for (std::size_t i = k + 1; i < rows; ++i) a[i][k] = 0.0;
    }

    std::vector<double> beta(cols, 0.0);
    for (std::size_t i = cols; i-- > 0;) {
        double sum = b[i];
        for (std::size_t j = i + 1; j < cols; ++j) sum -= a[i][j] * beta[j];
        if (std::fabs(a[i][i]) < 1e-14) {
            if (failure) *failure = "prob.collinear_design_matrix";
            return false;
        }
        beta[i] = sum / a[i][i];
    }

    double rss = 0.0;
    double meanY = 0.0;
    for (double value : y) meanY += value;
    meanY /= static_cast<double>(rows);
    double tss = 0.0;
    for (std::size_t row = 0; row < rows; ++row) {
        double fitted = 0.0;
        for (std::size_t j = 0; j < cols; ++j) fitted += x[row][j] * beta[j];
        const double residual = y[row] - fitted;
        rss += residual * residual;
        tss += (y[row] - meanY) * (y[row] - meanY);
    }
    *coefficients = beta;
    *rSquared = tss > 1e-300 ? 1.0 - rss / tss : 0.0;
    *residualStandardError =
        std::sqrt(rss / static_cast<double>(rows - cols));

    // R^-1 then cov = sigma^2 R^-1 (R^-1)^T.
    const double sigma2 = rss / static_cast<double>(rows - cols);
    std::vector<std::vector<double>> rinv(cols, std::vector<double>(cols, 0.0));
    for (std::size_t col = 0; col < cols; ++col) {
        std::vector<double> unit(cols, 0.0);
        unit[col] = 1.0;
        std::vector<double> solution(cols, 0.0);
        for (std::size_t i = cols; i-- > 0;) {
            double sum = unit[i];
            for (std::size_t j = i + 1; j < cols; ++j)
                sum -= a[i][j] * solution[j];
            solution[i] = sum / a[i][i];
        }
        for (std::size_t row = 0; row < cols; ++row) rinv[row][col] = solution[row];
    }
    standardErrors->assign(cols, 0.0);
    for (std::size_t i = 0; i < cols; ++i) {
        double variance = 0.0;
        for (std::size_t j = 0; j < cols; ++j) variance += rinv[i][j] * rinv[i][j];
        (*standardErrors)[i] = std::sqrt(std::max(0.0, variance * sigma2));
    }
    return true;
}

std::vector<double> ranks(const std::vector<double>& values) {
    const std::size_t n = values.size();
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (values[a] != values[b]) return values[a] < values[b];
        return a < b;
    });
    std::vector<double> result(n, 0.0);
    for (std::size_t i = 0; i < n;) {
        std::size_t j = i + 1;
        while (j < n && values[order[j]] == values[order[i]]) ++j;
        const double rank = (static_cast<double>(i) + static_cast<double>(j - 1)) / 2.0 +
                            1.0;
        for (std::size_t k = i; k < j; ++k) result[order[k]] = rank;
        i = j;
    }
    return result;
}

double varianceOf(const std::vector<double>& values, double mean) {
    if (values.size() < 2) return 0.0;
    double sum = 0.0;
    for (double value : values) {
        const double d = value - mean;
        sum += d * d;
    }
    return sum / static_cast<double>(values.size() - 1);
}

} // namespace

// ---------------------------------------------------------------- statistics

void WelfordStats::push(double x) {
    ++n;
    if (!has_values) {
        minimum = maximum = x;
        has_values = true;
    } else {
        minimum = std::min(minimum, x);
        maximum = std::max(maximum, x);
    }
    const double delta = x - mean;
    mean += delta / static_cast<double>(n);
    m2 += delta * (x - mean);
}

double WelfordStats::sampleVariance() const {
    return n > 1 ? m2 / static_cast<double>(n - 1) : 0.0;
}
double WelfordStats::populationVariance() const {
    return n > 0 ? m2 / static_cast<double>(n) : 0.0;
}
double WelfordStats::sampleSd() const { return std::sqrt(sampleVariance()); }

void WelfordBivariate::push(double x, double y) {
    ++n;
    const double dx = x - meanX;
    meanX += dx / static_cast<double>(n);
    const double dy = y - meanY;
    meanY += dy / static_cast<double>(n);
    m2X += dx * (x - meanX);
    m2Y += dy * (y - meanY);
    cXY += dx * (y - meanY);
}
double WelfordBivariate::sampleVarianceX() const {
    return n > 1 ? m2X / static_cast<double>(n - 1) : 0.0;
}
double WelfordBivariate::sampleVarianceY() const {
    return n > 1 ? m2Y / static_cast<double>(n - 1) : 0.0;
}
double WelfordBivariate::sampleCovariance() const {
    return n > 1 ? cXY / static_cast<double>(n - 1) : 0.0;
}
double WelfordBivariate::correlation() const {
    // A correlation needs a spread on both axes.  Returning zero for a
    // constant sample would claim "no relation" where the coefficient is
    // simply undefined; NaN lets the caller report that honestly.
    if (n < 2) return std::numeric_limits<double>::quiet_NaN();
    const double denominator = std::sqrt(m2X * m2Y);
    if (!(denominator > 0.0) || !std::isfinite(denominator))
        return std::numeric_limits<double>::quiet_NaN();
    return cXY / denominator;
}

double pearsonCorrelation(const std::vector<double>& x,
                          const std::vector<double>& y) {
    if (x.size() != y.size() || x.size() < 2) return std::numeric_limits<double>::quiet_NaN();
    for (std::size_t i = 0; i < x.size(); ++i) {
        if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
            return std::numeric_limits<double>::quiet_NaN();
    }
    WelfordBivariate stats;
    for (std::size_t i = 0; i < x.size(); ++i) stats.push(x[i], y[i]);
    return stats.correlation();
}

double spearmanCorrelation(const std::vector<double>& x,
                           const std::vector<double>& y) {
    if (x.size() != y.size() || x.size() < 2) return std::numeric_limits<double>::quiet_NaN();
    for (std::size_t i = 0; i < x.size(); ++i) {
        // ranks() sorts, and NaN has no defined order there.
        if (!std::isfinite(x[i]) || !std::isfinite(y[i]))
            return std::numeric_limits<double>::quiet_NaN();
    }
    return pearsonCorrelation(ranks(x), ranks(y));
}

bool simpleLinearRegression(const std::vector<double>& x,
                            const std::vector<double>& y,
                            RegressionResult* out) {
    if (!out || x.size() != y.size()) return false;
    std::vector<std::vector<double>> matrix;
    matrix.reserve(x.size());
    for (double value : x) matrix.push_back({value});
    return multipleLinearRegression(matrix, y, out);
}

bool exactLinearRegression(const std::vector<Rational>& x,
                           const std::vector<Rational>& y, Rational* slope,
                           Rational* intercept, Rational* rSquared) {
    if (!slope || !intercept || !rSquared || x.size() != y.size() ||
        x.size() < 2)
        return false;
    const Rational n(static_cast<long long>(x.size()));
    Rational sumX(0), sumY(0), sumXX(0), sumXY(0), sumYY(0);
    for (std::size_t i = 0; i < x.size(); ++i) {
        sumX = sumX + x[i];
        sumY = sumY + y[i];
        sumXX = sumXX + x[i] * x[i];
        sumXY = sumXY + x[i] * y[i];
        sumYY = sumYY + y[i] * y[i];
    }
    const Rational sxx = sumXX - sumX * sumX / n;
    if (sxx.isZero()) return false;
    const Rational sxy = sumXY - sumX * sumY / n;
    const Rational syy = sumYY - sumY * sumY / n;
    if (syy.isZero()) return false;
    *slope = sxy / sxx;
    *intercept = (sumY - (*slope) * sumX) / n;
    *rSquared = sxy * sxy / (sxx * syy);
    return true;
}

bool multipleLinearRegression(const std::vector<std::vector<double>>& x,
                              const std::vector<double>& y,
                              RegressionResult* out) {
    if (!out) return false;
    *out = RegressionResult{};
    if (x.empty() || x.size() != y.size() || !allFiniteRows(x) || !allFinite(y))
        return false;
    const std::size_t p = x[0].size() + 1;
    std::vector<std::vector<double>> design;
    design.reserve(x.size());
    for (const auto& row : x) {
        if (row.size() + 1 != p) return false;
        std::vector<double> withIntercept;
        withIntercept.reserve(p);
        withIntercept.push_back(1.0);
        withIntercept.insert(withIntercept.end(), row.begin(), row.end());
        design.push_back(std::move(withIntercept));
    }
    RegressionResult result;
    if (!householderLeastSquares(design, y, &result.coefficients,
                                 &result.standardErrors, &result.rSquared,
                                 &result.residualStandardError,
                                 &result.failure)) {
        // Keep the structured reason so the caller can say why it failed.
        *out = std::move(result);
        return false;
    }
    for (double coefficient : result.coefficients)
        if (!std::isfinite(coefficient)) return false;
    if (!std::isfinite(result.rSquared) ||
        !std::isfinite(result.residualStandardError))
        return false;
    result.ok = true;
    result.observations = y.size();
    *out = std::move(result);
    return true;
}

bool zTest(const std::vector<double>& sample, double nullMean, double sigma,
           TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (sample.empty() || !allFinite(sample) || !std::isfinite(nullMean) ||
        !(sigma > 0.0) || !std::isfinite(sigma))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double se = sigma / std::sqrt(static_cast<double>(sample.size()));
    if (!(se > 0.0)) return false;
    const double z = (stats.mean - nullMean) / se;
    if (!std::isfinite(z)) return false;
    TestResult result;
    result.ok = true;
    result.statistic = z;
    result.pValue = std::erfc(std::fabs(z) / kSqrt2);
    result.degreesOfFreedom = std::numeric_limits<double>::infinity();
    result.estimate = stats.mean;
    result.standardError = se;
    *out = result;
    return true;
}

bool oneSampleTTest(const std::vector<double>& sample, double nullMean,
                    TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (sample.size() < 2 || !allFinite(sample) || !std::isfinite(nullMean))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double se = stats.sampleSd() / std::sqrt(static_cast<double>(sample.size()));
    if (!(se > 0.0)) return false;
    const double t = (stats.mean - nullMean) / se;
    const double df = static_cast<double>(sample.size() - 1);
    TestResult result;
    result.ok = true;
    result.statistic = t;
    result.pValue = std::min(1.0, 2.0 * studentTUpperTail(std::fabs(t), df));
    result.degreesOfFreedom = df;
    result.estimate = stats.mean;
    result.standardError = se;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool twoSampleTTest(const std::vector<double>& a, const std::vector<double>& b,
                    bool paired, TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (!allFinite(a) || !allFinite(b)) return false;
    if (paired) {
        if (a.size() != b.size() || a.size() < 2) return false;
        std::vector<double> difference(a.size());
        for (std::size_t i = 0; i < a.size(); ++i) difference[i] = a[i] - b[i];
        return oneSampleTTest(difference, 0.0, out);
    }
    if (a.size() < 2 || b.size() < 2) return false;
    WelfordStats sa, sb;
    for (double value : a) sa.push(value);
    for (double value : b) sb.push(value);
    const double va = sa.sampleVariance() / static_cast<double>(a.size());
    const double vb = sb.sampleVariance() / static_cast<double>(b.size());
    const double se = std::sqrt(va + vb);
    if (!(se > 0.0)) return false;
    const double t = (sa.mean - sb.mean) / se;
    const double numerator = (va + vb) * (va + vb);
    const double denominator =
        va * va / static_cast<double>(a.size() - 1) +
        vb * vb / static_cast<double>(b.size() - 1);
    const double df = denominator > 0.0 ? numerator / denominator : 0.0;
    if (!(df > 0.0)) return false;
    TestResult result;
    result.ok = true;
    result.statistic = t;
    result.pValue = std::min(1.0, 2.0 * studentTUpperTail(std::fabs(t), df));
    result.degreesOfFreedom = df;
    result.estimate = sa.mean - sb.mean;
    result.standardError = se;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool pooledTTest(const std::vector<double>& a, const std::vector<double>& b,
                 TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (a.size() < 2 || b.size() < 2 || !allFinite(a) || !allFinite(b))
        return false;
    WelfordStats sa, sb;
    for (double value : a) sa.push(value);
    for (double value : b) sb.push(value);
    const double df =
        static_cast<double>(a.size() + b.size() - 2);
    const double pooledVariance =
        (static_cast<double>(a.size() - 1) * sa.sampleVariance() +
         static_cast<double>(b.size() - 1) * sb.sampleVariance()) /
        df;
    if (!(pooledVariance > 0.0)) return false;
    const double se =
        std::sqrt(pooledVariance * (1.0 / static_cast<double>(a.size()) +
                                    1.0 / static_cast<double>(b.size())));
    if (!(se > 0.0)) return false;
    const double t = (sa.mean - sb.mean) / se;
    TestResult result;
    result.ok = true;
    result.statistic = t;
    result.pValue = std::min(1.0, 2.0 * studentTUpperTail(std::fabs(t), df));
    result.degreesOfFreedom = df;
    result.estimate = sa.mean - sb.mean;
    result.standardError = se;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool chiSquareGoodnessOfFit(const std::vector<double>& observed,
                            const std::vector<double>& expected,
                            TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (observed.empty() || observed.size() != expected.size() ||
        observed.size() < 2 || !allFinite(observed) || !allFinite(expected))
        return false;
    double statistic = 0.0;
    for (std::size_t i = 0; i < observed.size(); ++i) {
        if (!(expected[i] > 0.0) || observed[i] < 0.0) return false;
        const double diff = observed[i] - expected[i];
        statistic += diff * diff / expected[i];
    }
    const double df = static_cast<double>(observed.size() - 1);
    TestResult result;
    result.ok = true;
    result.statistic = statistic;
    result.pValue = chiSquareUpperTail(statistic, df);
    result.degreesOfFreedom = df;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool chiSquareIndependence(const std::vector<std::vector<double>>& table,
                           TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (table.size() < 2 || !allFiniteRows(table)) return false;
    const std::size_t rows = table.size();
    const std::size_t cols = table[0].size();
    if (cols < 2) return false;
    std::vector<double> rowTotals(rows, 0.0), colTotals(cols, 0.0);
    double total = 0.0;
    for (std::size_t i = 0; i < rows; ++i) {
        if (table[i].size() != cols) return false;
        for (std::size_t j = 0; j < cols; ++j) {
            if (table[i][j] < 0.0) return false;
            rowTotals[i] += table[i][j];
            colTotals[j] += table[i][j];
            total += table[i][j];
        }
    }
    if (!(total > 0.0)) return false;
    double statistic = 0.0;
    for (std::size_t i = 0; i < rows; ++i)
        for (std::size_t j = 0; j < cols; ++j) {
            const double expected = rowTotals[i] * colTotals[j] / total;
            if (!(expected > 0.0)) continue;
            const double diff = table[i][j] - expected;
            statistic += diff * diff / expected;
        }
    const double df = static_cast<double>((rows - 1) * (cols - 1));
    TestResult result;
    result.ok = true;
    result.statistic = statistic;
    result.pValue = chiSquareUpperTail(statistic, df);
    result.degreesOfFreedom = df;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool oneWayAnova(const std::vector<std::vector<double>>& groups,
                 TestResult* out) {
    if (!out) return false;
    *out = TestResult{};
    if (groups.size() < 2 || !allFiniteRows(groups)) return false;
    std::size_t totalCount = 0;
    double grandSum = 0.0;
    for (const auto& group : groups) {
        if (group.empty()) return false;
        totalCount += group.size();
        for (double value : group) grandSum += value;
    }
    if (totalCount <= groups.size()) return false;
    const double grandMean = grandSum / static_cast<double>(totalCount);
    double between = 0.0, within = 0.0;
    for (const auto& group : groups) {
        double sum = 0.0;
        for (double value : group) sum += value;
        const double mean = sum / static_cast<double>(group.size());
        between += static_cast<double>(group.size()) * (mean - grandMean) *
                   (mean - grandMean);
        for (double value : group) within += (value - mean) * (value - mean);
    }
    const double df1 = static_cast<double>(groups.size() - 1);
    const double df2 = static_cast<double>(totalCount - groups.size());
    if (!(within > 0.0) || !(df2 > 0.0) || !std::isfinite(within) ||
        !std::isfinite(between))
        return false;
    const double f = (between / df1) / (within / df2);
    TestResult result;
    result.ok = true;
    result.statistic = f;
    result.pValue = fUpperTail(f, df1, df2);
    result.degreesOfFreedom = df1;
    if (!finiteTestResult(result)) return false;
    *out = result;
    return true;
}

bool confidenceIntervalMean(const std::vector<double>& sample,
                            double confidence, double* lower, double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (sample.size() < 2 || !allFinite(sample) || !(confidence > 0.0) ||
        !(confidence < 1.0))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double df = static_cast<double>(sample.size() - 1);
    const double critical = studentTQuantile(0.5 + confidence / 2.0, df);
    const double margin = critical * stats.sampleSd() /
                          std::sqrt(static_cast<double>(sample.size()));
    *lower = stats.mean - margin;
    *upper = stats.mean + margin;
    if (!std::isfinite(*lower) || !std::isfinite(*upper)) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalMeanKnownSigma(const std::vector<double>& sample,
                                      double sigma, double confidence,
                                      double* lower, double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (sample.empty() || !allFinite(sample) || !(sigma > 0.0) ||
        !std::isfinite(sigma) || !(confidence > 0.0) ||
        !(confidence < 1.0))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double critical = normalQuantile(0.5 + confidence / 2.0);
    const double margin =
        critical * sigma / std::sqrt(static_cast<double>(sample.size()));
    *lower = stats.mean - margin;
    *upper = stats.mean + margin;
    if (!std::isfinite(*lower) || !std::isfinite(*upper)) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalProportion(int successes, int trials,
                                  double confidence,
                                  ProportionIntervalMethod method,
                                  double* lower, double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (trials <= 0 || successes < 0 || successes > trials ||
        !(confidence > 0.0) || !(confidence < 1.0))
        return false;
    const double n = static_cast<double>(trials);
    const double p = static_cast<double>(successes) / n;
    const double alpha = 1.0 - confidence;
    const double z = normalQuantile(1.0 - alpha / 2.0);
    switch (method) {
    case ProportionIntervalMethod::Wald: {
        const double margin = z * std::sqrt(p * (1.0 - p) / n);
        *lower = p - margin;
        *upper = p + margin;
        break;
    }
    case ProportionIntervalMethod::Wilson: {
        const double z2 = z * z;
        const double denominator = 1.0 + z2 / n;
        const double centre = (p + z2 / (2.0 * n)) / denominator;
        const double half =
            z * std::sqrt(p * (1.0 - p) / n + z2 / (4.0 * n * n)) /
            denominator;
        *lower = centre - half;
        *upper = centre + half;
        break;
    }
    case ProportionIntervalMethod::ClopperPearson: {
        *lower = successes == 0
                     ? 0.0
                     : betaQuantile(alpha / 2.0, static_cast<double>(successes),
                                    static_cast<double>(trials - successes + 1));
        *upper = successes == trials
                     ? 1.0
                     : betaQuantile(1.0 - alpha / 2.0,
                                    static_cast<double>(successes + 1),
                                    static_cast<double>(trials - successes));
        break;
    }
    }
    if (!std::isfinite(*lower) || !std::isfinite(*upper) || *lower > *upper) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalVariance(const std::vector<double>& sample,
                                double confidence, double* lower,
                                double* upper) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (sample.size() < 2 || !allFinite(sample) || !(confidence > 0.0) ||
        !(confidence < 1.0))
        return false;
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    const double df = static_cast<double>(sample.size() - 1);
    const double variance = stats.sampleVariance();
    const double alpha = 1.0 - confidence;
    const double lowerCritical = chiSquareQuantile(1.0 - alpha / 2.0, df);
    const double upperCritical = chiSquareQuantile(alpha / 2.0, df);
    if (!(lowerCritical > 0.0) || !(upperCritical > 0.0)) return false;
    *lower = df * variance / lowerCritical;
    *upper = df * variance / upperCritical;
    if (!std::isfinite(*lower) || !std::isfinite(*upper) || *lower > *upper) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    return true;
}

bool confidenceIntervalMeanDifference(const std::vector<double>& a,
                                      const std::vector<double>& b,
                                      double confidence, double* lower,
                                      double* upper,
                                      double* degreesOfFreedom) {
    if (!lower || !upper) return false;
    *lower = 0.0;
    *upper = 0.0;
    if (degreesOfFreedom) *degreesOfFreedom = 0.0;
    if (a.size() < 2 || b.size() < 2 || !allFinite(a) || !allFinite(b) ||
        !(confidence > 0.0) || !(confidence < 1.0))
        return false;
    WelfordStats first;
    WelfordStats second;
    for (double value : a) first.push(value);
    for (double value : b) second.push(value);
    const double na = static_cast<double>(a.size());
    const double nb = static_cast<double>(b.size());
    const double va = first.sampleVariance() / na;
    const double vb = second.sampleVariance() / nb;
    const double difference = first.mean - second.mean;
    const double standardError = std::sqrt(va + vb);
    if (!std::isfinite(difference) || !std::isfinite(standardError))
        return false;
    if (standardError == 0.0) {
        *lower = difference;
        *upper = difference;
        return true;
    }
    const double denominator = va * va / (na - 1.0) + vb * vb / (nb - 1.0);
    if (!(denominator > 0.0)) return false;
    const double df = (va + vb) * (va + vb) / denominator;
    if (!(df > 0.0) || !std::isfinite(df)) return false;
    const double critical = studentTQuantile(0.5 + confidence / 2.0, df);
    const double margin = critical * standardError;
    *lower = difference - margin;
    *upper = difference + margin;
    if (!std::isfinite(*lower) || !std::isfinite(*upper) || *lower > *upper) {
        *lower = 0.0;
        *upper = 0.0;
        return false;
    }
    if (degreesOfFreedom) *degreesOfFreedom = df;
    return true;
}

} // namespace probability
} // namespace infinit
