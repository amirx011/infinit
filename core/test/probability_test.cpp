// Exact and certified probability & statistics: conditioning, PMFs, CDFs,
// estimators, hypothesis tests and Markov chains.  Every expected number is an
// independent reference value, never a copy of an engine intermediate.
#include "infinit/probability.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace infinit::probability;
using ode::Rational;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static void expectRational(const Rational& actual, const Rational& expected,
                           const std::string& what) {
    expect(actual == expected,
           what + " (got " + ode::rationalToString(actual) + ", want " +
               ode::rationalToString(expected) + ")");
}

static void expectNear(double actual, double expected, double tolerance,
                       const std::string& what) {
    const double scale = std::max(1.0, std::fabs(expected));
    expect(std::isfinite(actual) && std::fabs(actual - expected) <=
                                         tolerance * scale,
           what + " (got " + std::to_string(actual) + ", want " +
               std::to_string(expected) + ")");
}

// ------------------------------------------------------------------ conditioning

static void testConditioning() {
    // Urn: P(A)=1/3, P(B)=2/3, P(C|A)=1/2, P(C|B)=1/4.
    Rational total;
    expect(totalProbability({Rational(1, 3), Rational(2, 3)},
                            {Rational(1, 2), Rational(1, 4)}, &total),
           "total probability runs");
    // 1/3*1/2 + 2/3*1/4 = 1/6 + 1/6 = 1/3.
    expectRational(total, Rational(1, 3), "law of total probability");

    std::vector<Rational> posterior;
    expect(bayesPosterior({Rational(1, 3), Rational(2, 3)},
                          {Rational(1, 2), Rational(1, 4)}, &posterior),
           "Bayes runs");
    expect(posterior.size() == 2, "two posteriors");
    // P(A|C) = (1/6)/(1/3) = 1/2, P(B|C) = 1/2.
    expectRational(posterior[0], Rational(1, 2), "posterior of A");
    expectRational(posterior[1], Rational(1, 2), "posterior of B");
    expectRational(posterior[0] + posterior[1], Rational(1),
                   "posteriors sum to one");

    bool flag = false;
    expect(independent(Rational(1, 2), Rational(1, 3), Rational(1, 6), &flag),
           "independence check runs");
    expect(flag, "1/2 and 1/3 with 1/6 are independent");
    expect(independent(Rational(1, 2), Rational(1, 2), Rational(1, 2), &flag),
           "dependent check runs");
    expect(!flag, "1/2 and 1/2 with 1/2 are not independent");

    expect(!totalProbability({Rational(1, 2), Rational(1, 2)},
                             {Rational(3, 2), Rational(1, 4)}, &total),
           "an impossible conditional is refused");
}

// ------------------------------------------------------------------ discrete PMF

static void testDiscretePmf() {
    Rational value;
    // Binomial(10, 1/2): P(X=5) = 252/1024 = 63/256.
    expect(binomialPmf(10, 5, Rational(1, 2), &value), "binomial PMF runs");
    expectRational(value, Rational(63, 256), "binomial(10,1/2) at 5");

    // P(X<=5) = (1+10+45+120+210+252)/1024 = 638/1024 = 319/512.
    expect(binomialCdf(10, 5, Rational(1, 2), &value), "binomial CDF runs");
    expectRational(value, Rational(319, 512), "binomial(10,1/2) CDF at 5");

    // Geometric(1/2): P(X=3) = (1/2)^3 = 1/8.
    expect(geometricPmf(3, Rational(1, 2), &value), "geometric PMF runs");
    expectRational(value, Rational(1, 8), "geometric(1/2) at 3");
    // P(X<=3) = 1 - (1/2)^3 = 7/8.
    expect(geometricCdf(3, Rational(1, 2), &value), "geometric CDF runs");
    expectRational(value, Rational(7, 8), "geometric(1/2) CDF at 3");

    // Negative binomial: 3 failures before 2 successes with p=1/2.
    // C(4,3) * (1/2)^2 * (1/2)^3 = 4/32 = 1/8.
    expect(negativeBinomialPmf(3, 2, Rational(1, 2), &value),
           "negative binomial runs");
    expectRational(value, Rational(1, 8), "negative binomial(3 failures,2)");

    // Hypergeometric: 5 red, 5 blue, draw 3, observed 2 red.
    // C(5,2)*C(5,1)/C(10,3) = 10*5/120 = 5/12.
    expect(hypergeometricPmf(10, 5, 3, 2, &value), "hypergeometric runs");
    expectRational(value, Rational(5, 12), "hypergeometric(10,5,3,2)");

    expect(!binomialPmf(5, 6, Rational(1, 2), &value),
           "k > n is refused");
    expect(!binomialPmf(5, 2, Rational(3, 2), &value),
           "an impossible p is refused");
    expect(!hypergeometricPmf(4, 3, 3, 5, &value),
           "an impossible hypergeometric draw is refused");

    // Poisson(2): P(X=3) = e^-2 * 8/6.
    expectNear(poissonPmf(3, 2.0), std::exp(-2.0) * 8.0 / 6.0, 1e-12,
               "Poisson(2) at 3");
    expectNear(poissonCdf(3, 2.0),
               std::exp(-2.0) * (1.0 + 2.0 + 2.0 + 4.0 / 3.0), 1e-12,
               "Poisson(2) CDF at 3");
    expect(logBinomialPmf(10, 5, 0.5) < 0.0, "log binomial is negative");
    expectNear(std::exp(logBinomialPmf(10, 5, 0.5)), 63.0 / 256.0, 1e-12,
               "log binomial matches the PMF");
}

static void testMoments() {
    // Binomial(10, 1/2): mean 5, variance 5/2, symmetric.
    MomentSummary m = binomialMoments(10, Rational(1, 2));
    expect(m.ok && m.exact, "binomial moments are exact");
    expectRational(m.meanExact, Rational(5), "binomial mean is np");
    expectRational(m.varianceExact, Rational(5, 2), "binomial variance is npq");
    expectNear(m.skewness, 0.0, 1e-12, "a symmetric binomial has zero skew");

    // Binomial(4, 1/4): mean 1, variance 3/4, skew (3/4-1/4)/sqrt(3/4) = 1/sqrt(3).
    m = binomialMoments(4, Rational(1, 4));
    expectRational(m.meanExact, Rational(1), "binomial(4,1/4) mean");
    expectRational(m.varianceExact, Rational(3, 4), "binomial(4,1/4) variance");
    expectNear(m.skewness, 1.0 / std::sqrt(3.0), 1e-12,
               "binomial(4,1/4) skewness");

    // Geometric(1/2): mean 2, variance 2, skew (3/2)/sqrt(1/2) = 3/sqrt(2).
    m = geometricMoments(Rational(1, 2));
    expect(m.ok && m.exact, "geometric moments are exact");
    expectRational(m.meanExact, Rational(2), "geometric mean is 1/p");
    expectRational(m.varianceExact, Rational(2), "geometric variance is q/p^2");
    expectNear(m.skewness, 3.0 / std::sqrt(2.0), 1e-12, "geometric skewness");

    // Negative binomial with 2 successes and p=1/2: mean 2, variance 4.
    m = negativeBinomialMoments(2, Rational(1, 2));
    expect(m.ok && m.exact, "negative binomial moments are exact");
    expectRational(m.meanExact, Rational(2), "negative binomial mean");
    expectRational(m.varianceExact, Rational(4), "negative binomial variance");
    // (2 - p) / sqrt(r q) and 6/r + p^2/(r q) for r = 2, p = 1/2.
    expectNear(m.skewness, 1.5, 1e-12, "negative binomial skewness");
    expectNear(m.excessKurtosis, 3.25, 1e-12, "negative binomial excess kurtosis");

    m = poissonMoments(4.0);
    expect(m.ok && !m.exact, "Poisson moments are numeric");
    expectNear(m.mean, 4.0, 1e-15, "Poisson mean is lambda");
    expectNear(m.variance, 4.0, 1e-15, "Poisson variance is lambda");
    expectNear(m.skewness, 0.5, 1e-15, "Poisson skewness is 1/sqrt(lambda)");

    m = normalMoments(3.0, 2.0);
    expectNear(m.mean, 3.0, 0.0, "normal mean");
    expectNear(m.variance, 4.0, 0.0, "normal variance");
    expectNear(m.skewness, 0.0, 0.0, "normal skewness");
    expectNear(m.excessKurtosis, 0.0, 0.0, "normal excess kurtosis");

    m = exponentialMoments(2.0);
    expectNear(m.mean, 0.5, 1e-15, "exponential mean is 1/rate");
    expectNear(m.variance, 0.25, 1e-15, "exponential variance");
    expectNear(m.skewness, 2.0, 0.0, "exponential skewness");
    expectNear(m.excessKurtosis, 6.0, 0.0, "exponential excess kurtosis");

    expect(!binomialMoments(-1, Rational(1, 2)).ok,
           "a negative binomial size is refused");
    expect(!geometricMoments(Rational(0)).ok, "p = 0 is refused");
}

// ---------------------------------------------------------- continuous CDFs

static void testContinuous() {
    expectNear(normalPdf(0.0), 1.0 / std::sqrt(2.0 * 3.14159265358979323846),
               1e-12, "standard normal density at 0");
    expectNear(normalCdf(0.0), 0.5, 1e-12, "standard normal CDF at 0");
    expectNear(normalCdf(1.959963984540054), 0.975, 1e-9,
               "normal 97.5th percentile");
    expectNear(normalQuantile(0.975), 1.959963984540054, 1e-9,
               "normal quantile inverts the CDF");
    expectNear(normalQuantile(normalCdf(1.234)), 1.234, 1e-9,
               "normal round trip");
    expectNear(normalCdf(5.0, 5.0, 2.0), 0.5, 1e-12,
               "shifted normal CDF at the mean");

    expectNear(exponentialCdf(1.0, 2.0), 1.0 - std::exp(-2.0), 1e-12,
               "exponential CDF");
    expectNear(exponentialPdf(0.0, 3.0), 3.0, 1e-12, "exponential density");

    expectNear(gammaCdf(1.0, 1.0, 1.0), 1.0 - std::exp(-1.0), 1e-12,
               "Gamma(1,1) equals Exponential(1)");
    expectNear(gammaCdf(4.0, 3.0, 1.0),
               1.0 - std::exp(-4.0) * (1.0 + 4.0 + 8.0), 1e-12,
               "Gamma(3,1) CDF is the Erlang sum");
    expectNear(gammaQuantile(gammaCdf(2.5, 2.0, 0.5), 2.0, 0.5), 2.5, 1e-8,
               "gamma quantile round trip");

    expectNear(betaCdf(0.5, 1.0, 1.0), 0.5, 1e-12,
               "uniform Beta(1,1) at 1/2");
    expectNear(betaCdf(0.5, 2.0, 2.0), 0.5, 1e-12, "Beta(2,2) at 1/2");
    expectNear(betaQuantile(betaCdf(0.3, 2.0, 5.0), 2.0, 5.0), 0.3, 1e-8,
               "beta quantile round trip");

    expectNear(chiSquareCdf(3.841458820694124, 1.0), 0.95, 1e-9,
               "chi-square 95% point with 1 df");
    expectNear(chiSquareCdf(18.307038053275146, 10.0), 0.95, 1e-9,
               "chi-square 95% point with 10 df");
    expectNear(chiSquareQuantile(0.95, 10.0), 18.307038053275146, 1e-7,
               "chi-square quantile");

    expectNear(studentTCdf(2.228138851986274, 10.0), 0.975, 1e-9,
               "t 97.5% point with 10 df");
    expectNear(studentTCdf(0.0, 7.0), 0.5, 1e-12, "t CDF at zero");
    expectNear(studentTQuantile(0.975, 10.0), 2.228138851986274, 1e-7,
               "t quantile");
    // The lower tail must be bracketed too: the old bisection stopped at -1
    // and returned -1 for every p below 1/2.
    expectNear(studentTQuantile(0.05, 5.0), -2.0150483733330232, 1e-9,
               "t lower quantile with 5 df");
    expectNear(studentTQuantile(0.025, 1.0), -12.706204736174697, 1e-8,
               "t lower quantile with 1 df");
    expect(std::isinf(normalQuantile(0.0)) && normalQuantile(0.0) < 0.0,
           "the 0 quantile is -infinity");
    expect(std::isinf(normalQuantile(1.0)) && normalQuantile(1.0) > 0.0,
           "the 1 quantile is +infinity");
    expectNear(regularizedIncompleteBeta(-3.0, 2.0, 3.0), 0.0, 0.0,
               "I_x below zero saturates at 0");
    expectNear(regularizedIncompleteBeta(4.0, 2.0, 3.0), 1.0, 0.0,
               "I_x above one saturates at 1");

    // For df1 = 2 the F CDF is exactly 1 - (1 + 2x/df2)^(-df2/2), so the
    // 95% point is 5*(20^(1/5) - 1).
    const double f95 = 5.0 * (std::pow(20.0, 0.2) - 1.0);
    expectNear(fCdf(f95, 2.0, 10.0), 0.95, 1e-9,
               "F 95% point with (2,10) df");
    expectNear(fQuantile(0.95, 2.0, 10.0), f95, 1e-7, "F quantile");

    // A probability outside [0, 1] or a NaN has no quantile; solving for it
    // would bisect on a flat function and return a meaningless bracket edge.
    const double nan = std::numeric_limits<double>::quiet_NaN();
    expect(std::isnan(gammaQuantile(nan, 2.0, 1.0)), "NaN gamma probability");
    expect(std::isnan(gammaQuantile(1.5, 2.0, 1.0)), "gamma p above one");
    expect(std::isnan(betaQuantile(-0.1, 2.0, 3.0)), "beta p below zero");
    expect(std::isnan(chiSquareQuantile(2.0, 3.0)), "chi-square p above one");
    expect(std::isnan(studentTQuantile(std::numeric_limits<double>::infinity(), 3.0)),
           "infinite t probability");
    expect(std::isnan(fQuantile(-1.0, 2.0, 3.0)), "F p below zero");

    expectNear(weibullCdf(1.0, 1.0, 1.0), 1.0 - std::exp(-1.0), 1e-12,
               "Weibull(1,1) equals Exponential(1)");
    expectNear(lognormalCdf(std::exp(0.0), 0.0, 1.0), 0.5, 1e-12,
               "lognormal CDF at the median");
    expectNear(cauchyCdf(0.0, 0.0, 1.0), 0.5, 1e-12, "Cauchy CDF at 0");
    expectNear(uniformCdf(0.25, 0.0, 1.0), 0.25, 1e-12, "uniform CDF");

    expect(std::isnan(normalCdf(0.0, 0.0, 0.0)), "a non-positive sd is NaN");
    // The regularized incomplete beta saturates outside [0, 1] (master plan
    // 3.5): the CDF of a value above the support is 1, not NaN.
    expectNear(betaCdf(2.0, 1.0, 1.0), 1.0, 1e-15, "beta CDF above the support");
    expectNear(betaCdf(-1.0, 1.0, 1.0), 0.0, 1e-15, "beta CDF below the support");
}

// ----------------------------------------------------------------- statistics

static void testStatistics() {
    const std::vector<double> sample = {2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0};
    WelfordStats stats;
    for (double value : sample) stats.push(value);
    expectNear(stats.mean, 5.0, 1e-15, "Welford mean");
    // Population variance is exactly 4, sample variance 32/7.
    expectNear(stats.populationVariance(), 4.0, 1e-15,
               "Welford population variance");
    expectNear(stats.sampleVariance(), 32.0 / 7.0, 1e-15,
               "Welford sample variance");
    expectNear(stats.minimum, 2.0, 0.0, "Welford minimum");
    expectNear(stats.maximum, 9.0, 0.0, "Welford maximum");

    const std::vector<double> x = {1.0, 2.0, 3.0, 4.0, 5.0};
    const std::vector<double> y = {2.0, 4.0, 6.0, 8.0, 10.0};
    expectNear(pearsonCorrelation(x, y), 1.0, 1e-12,
               "a perfect line has correlation 1");
    expectNear(spearmanCorrelation(x, y), 1.0, 1e-12,
               "a monotone line has rank correlation 1");
    expectNear(spearmanCorrelation({1.0, 2.0, 3.0}, {3.0, 2.0, 1.0}), -1.0,
               1e-12, "a decreasing line has rank correlation -1");
    // A constant series has no defined correlation; zero would claim one.
    expect(std::isnan(pearsonCorrelation({1.0, 1.0, 1.0}, {2.0, 3.0, 4.0})),
           "a constant series has an undefined correlation");
    expect(std::isnan(spearmanCorrelation({1.0, 1.0, 1.0}, {2.0, 3.0, 4.0})),
           "a constant series has an undefined rank correlation");
    expect(std::isnan(pearsonCorrelation(
               {1.0, std::numeric_limits<double>::quiet_NaN(), 3.0},
               {1.0, 2.0, 3.0})),
           "a NaN observation is refused");

    RegressionResult fit;
    expect(simpleLinearRegression(x, y, &fit), "simple regression runs");
    expect(fit.coefficients.size() == 2, "intercept and slope");
    expectNear(fit.coefficients[0], 0.0, 1e-12, "the intercept is zero");
    expectNear(fit.coefficients[1], 2.0, 1e-12, "the slope is two");
    expectNear(fit.rSquared, 1.0, 1e-12, "a perfect fit has R^2 = 1");
    expect(fit.observations == 5, "the observation count");

    const std::vector<std::vector<double>> design = {
        {0.0}, {1.0}, {2.0}, {3.0}};
    const std::vector<double> response = {1.0, 3.0, 5.0, 7.0};
    expect(multipleLinearRegression(design, response, &fit),
           "multiple regression runs");
    expectNear(fit.coefficients[0], 1.0, 1e-12, "the intercept is one");
    expectNear(fit.coefficients[1], 2.0, 1e-12, "the slope is two");

    {
        // The same data with exact rational arithmetic: 3/5 x + 11/5, R^2 3/5.
        const std::vector<Rational> exactX = {1, 2, 3, 4, 5};
        const std::vector<Rational> exactY = {2, 4, 5, 4, 5};
        Rational exactSlope, exactIntercept, exactR2;
        expect(exactLinearRegression(exactX, exactY, &exactSlope,
                                     &exactIntercept, &exactR2),
               "exact regression runs");
        expectRational(exactSlope, Rational(3, 5), "the exact slope is 3/5");
        expectRational(exactIntercept, Rational(11, 5),
                       "the exact intercept is 11/5");
        expectRational(exactR2, Rational(3, 5), "the exact R^2 is 3/5");
        expect(!exactLinearRegression({2, 2, 2, 2}, {1, 2, 3, 4},
                                      &exactSlope, &exactIntercept, &exactR2),
               "exact regression refuses a constant predictor");
        expect(!exactLinearRegression({1, 2, 3}, {2, 2, 2}, &exactSlope,
                                      &exactIntercept, &exactR2),
               "exact regression refuses a constant response");
    }

    // A constant predictor makes the design rank-deficient.  The fit must fail
    // with the structured reason instead of dividing by a zero pivot.
    expect(!simpleLinearRegression({2.0, 2.0, 2.0, 2.0}, {1.0, 2.0, 3.0, 4.0},
                                   &fit),
           "a constant predictor is refused");
    expect(fit.failure == "prob.collinear_design_matrix",
           "the rank-deficient design carries its code");
    expect(!multipleLinearRegression(
               {{1.0, 2.0}, {2.0, 3.0}, {3.0, 4.0}, {4.0, 5.0},
                {5.0, 6.0}},
               {1.0, 2.0, 3.0, 4.0, 5.0}, &fit),
           "a duplicated predictor is refused");
    expect(fit.failure == "prob.collinear_design_matrix",
           "the duplicated predictor is reported as collinear");

    TestResult result;
    expect(zTest({1.0, 2.0, 3.0, 4.0, 5.0}, 3.0, 1.0, &result), "z-test runs");
    expectNear(result.statistic, 0.0, 1e-12, "the z statistic at the mean");
    expectNear(result.pValue, 1.0, 1e-12, "the p-value at the mean");

    expect(oneSampleTTest(sample, 5.0, &result), "one-sample t-test runs");
    expectNear(result.statistic, 0.0, 1e-12, "t is zero at the mean");
    expectNear(result.pValue, 1.0, 1e-12, "p is one at the mean");
    expect(oneSampleTTest({1.0, 2.0, 3.0, 4.0, 5.0}, 10.0, &result),
           "a far null mean runs");
    expect(result.pValue < 0.01, "a far null mean is significant");

    expect(twoSampleTTest({1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}, false, &result),
           "two-sample t-test runs");
    expect(result.estimate < 0.0, "the second sample is larger");
    // Differences -1, -2, -3: mean -2, sample sd 1, t = -2*sqrt(3).
    expect(twoSampleTTest({1.0, 2.0, 3.0}, {2.0, 4.0, 6.0}, true, &result),
           "paired t-test runs");
    expectNear(result.estimate, -2.0, 1e-12, "the paired mean difference");
    expectNear(result.statistic, -2.0 * std::sqrt(3.0), 1e-12,
               "the paired t statistic");

    expect(pooledTTest({1.0, 2.0, 3.0, 4.0, 5.0},
                       {2.0, 4.0, 5.0, 4.0, 5.0}, &result),
           "the pooled two-sample t-test runs");
    expectNear(result.statistic, -1.11803399, 1e-8, "the pooled t statistic");
    expectNear(result.pValue, 0.29599930, 1e-8, "the pooled p-value");
    expectNear(result.degreesOfFreedom, 8.0, 0.0,
               "the pooled test has n1+n2-2 df");
    expect(!pooledTTest({1.0, 2.0},
                        {1.0, std::numeric_limits<double>::quiet_NaN()},
                        &result),
           "a NaN pooled sample is refused");

    expect(chiSquareGoodnessOfFit({10.0, 20.0, 30.0}, {20.0, 20.0, 20.0},
                                  &result),
           "goodness of fit runs");
    expectNear(result.statistic, 10.0, 1e-12, "the chi-square statistic");
    expectNear(result.degreesOfFreedom, 2.0, 0.0, "two degrees of freedom");

    expect(chiSquareIndependence({{10.0, 20.0}, {20.0, 10.0}}, &result),
           "independence test runs");
    expectNear(result.degreesOfFreedom, 1.0, 0.0, "a 2x2 table has 1 df");
    expect(result.pValue < 0.05, "the table is dependent");

    expect(oneWayAnova({{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0}}, &result),
           "ANOVA runs");
    expect(result.statistic > 0.0, "a positive F statistic");
    expectNear(result.degreesOfFreedom, 1.0, 0.0, "between-group df");

    // Studentized range reference values from SciPy
    // (studentized_range.cdf / ppf), independent of the quadrature here.
    expectNear(studentizedRangeCdf(3.0, 3, 6.0), 0.8345403482804729, 1e-8,
               "studentized range CDF at q = 3");
    expectNear(studentizedRangeCdf(5.196152422706632, 3, 6.0),
               0.9757709465875758, 1e-8, "studentized range CDF at q = 5.196");
    expectNear(studentizedRangeQuantile(0.95, 3, 6.0), 4.339195476520278,
               1e-7, "studentized range 95% critical value");
    // With two groups Q = sqrt(2) |t_df|, so the CDF is 2 F_t(q/sqrt2) - 1.
    expectNear(studentizedRangeCdf(3.0, 2, 4.0), 0.8988084927817046, 1e-8,
               "two groups reduce to the two-sided t tail");
    expect(std::isnan(studentizedRangeCdf(1.0, 1, 6.0)),
           "a single group has no studentized range");
    expect(std::isnan(studentizedRangeQuantile(1.0, 3, 6.0)),
           "a degenerate quantile level is refused");

    double lower = 0.0, upper = 0.0;
    expect(confidenceIntervalMean(sample, 0.95, &lower, &upper),
           "confidence interval runs");
    expectNear(0.5 * (lower + upper), 5.0, 1e-9, "the interval is centred");
    expect(lower < 5.0 && upper > 5.0, "the interval brackets the mean");

    // Non-finite inputs and parameters must fail rather than report a NaN as
    // a successful test, and a failure must not leave an old result behind.
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    // Every interval family refuses invalid inputs and reports finite bounds.
    const std::vector<double> ciSample = {1.0, 2.0, 3.0, 4.0, 5.0};
    expect(confidenceIntervalMeanKnownSigma(ciSample, 1.0, 0.95, &lower,
                                            &upper),
           "a known-sigma mean interval runs");
    expectNear(lower, 2.12347753, 1e-7, "the z lower bound");
    expectNear(upper, 3.87652247, 1e-7, "the z upper bound");
    expect(!confidenceIntervalMeanKnownSigma(ciSample, 0.0, 0.95, &lower,
                                             &upper),
           "a zero sigma is refused");

    expect(confidenceIntervalProportion(
               8, 10, 0.95, ProportionIntervalMethod::Wald, &lower, &upper),
           "a Wald proportion interval runs");
    expectNear(lower, 0.55208199, 1e-7, "the Wald lower bound");
    expectNear(upper, 1.04791801, 1e-7, "the Wald upper bound");
    expect(confidenceIntervalProportion(
               8, 10, 0.95, ProportionIntervalMethod::ClopperPearson, &lower,
               &upper),
           "a Clopper-Pearson interval runs");
    expectNear(lower, 0.44390454, 1e-7, "the exact lower bound");
    expectNear(upper, 0.97478927, 1e-7, "the exact upper bound");
    expect(!confidenceIntervalProportion(
               11, 10, 0.95, ProportionIntervalMethod::Wilson, &lower, &upper),
           "more successes than trials is refused");

    expect(confidenceIntervalVariance(ciSample, 0.95, &lower, &upper),
           "a variance interval runs");
    expectNear(lower, 0.89740131, 1e-7, "the variance lower bound");
    expectNear(upper, 20.6433054, 1e-7, "the variance upper bound");
    expect(!confidenceIntervalVariance({1.0, nan, 3.0}, 0.95, &lower, &upper),
           "a NaN variance sample is refused");

    double df = 0.0;
    expect(confidenceIntervalMeanDifference(
               {1.0, 2.0, 3.0, 4.0, 5.0}, {2.0, 4.0, 5.0, 4.0, 5.0}, 0.95,
               &lower, &upper, &df),
           "a Welch difference interval runs");
    expectNear(lower, -3.0852082, 1e-7, "the difference lower bound");
    expectNear(upper, 1.0852082, 1e-7, "the difference upper bound");
    expectNear(df, 7.52941176, 1e-7, "the Welch degrees of freedom");
    expect(!confidenceIntervalMeanDifference(
               {1.0, nan, 3.0}, {2.0, 3.0, 4.0}, 0.95, &lower, &upper, &df),
           "a NaN difference sample is refused");

    expect(zTest({1.0, 2.0, 3.0}, 0.0, 1.0, &result), "a finite z-test runs");
    expect(!zTest({1.0, nan, 3.0}, 0.0, 1.0, &result),
           "a NaN sample is refused");
    expect(!result.ok, "a refused z-test clears its result");
    expect(!zTest({1.0, 2.0, 3.0}, 0.0, inf, &result),
           "an infinite sigma is refused");
    expect(!oneSampleTTest({1.0, nan, 3.0}, 0.0, &result),
           "a NaN one-sample t-test is refused");
    expect(!twoSampleTTest({1.0, 2.0, 3.0}, {1.0, nan}, false, &result),
           "a NaN two-sample t-test is refused");
    expect(!chiSquareGoodnessOfFit({1.0, nan}, {2.0, 3.0}, &result),
           "a NaN chi-square sample is refused");
    expect(!oneWayAnova({{1.0, 2.0}, {inf, 3.0}}, &result),
           "an infinite ANOVA group is refused");
    expect(!confidenceIntervalMean({1.0, nan, 3.0}, 0.95, &lower, &upper),
           "a NaN confidence interval is refused");
    expect(!simpleLinearRegression({1.0, 2.0, 3.0}, {2.0, nan, 4.0}, &fit),
           "a NaN regression is refused");
    expect(!fit.ok, "a refused regression clears its result");

    // Values large enough to overflow the intermediate sums must refuse, not
    // report an infinite statistic as a successful test.
    expect(!oneSampleTTest({1e308, -1e308, 0.0}, 0.0, &result),
           "an overflowing t-test is refused");
    expect(!chiSquareGoodnessOfFit({1e308, 0.0}, {1.0, 1.0}, &result),
           "an overflowing chi-square test is refused");
    expect(!oneWayAnova({{1e308, -1e308}, {1.0, 2.0}}, &result),
           "an overflowing ANOVA is refused");

    // A tail below the CDF's resolution must survive: 1 - CDF rounds x=100,
    // df=10 to exactly zero.  Reference values come from a 40-digit mpmath
    // evaluation, not from the engine.
    const std::vector<double> elevenObserved(11, 21.0);
    const std::vector<double> elevenExpected(11, 11.0);
    expect(chiSquareGoodnessOfFit(elevenObserved, elevenExpected, &result),
           "an eleven-bin chi-square runs");
    expectNear(result.statistic, 100.0, 1e-9, "the chi-square statistic is 100");
    expectNear(result.pValue, 5.449701982920529e-17, 1e-28,
               "the tiny chi-square upper tail stays accurate");

    const double shift = 10.0 / std::sqrt(1000.0);
    std::vector<double> shifted;
    for (int i = 0; i < 500; ++i) shifted.push_back(shift - 1.0);
    for (int i = 0; i < 500; ++i) shifted.push_back(shift + 1.0);
    expect(oneSampleTTest(shifted, 0.0, &result), "the shifted sample tests");
    expectNear(result.statistic, 9.994998749374618, 1e-12,
               "the shifted t statistic");
    expectNear(result.pValue, 1.7492958828879507e-22, 1e-30,
               "the tiny t upper tail stays accurate");
}

// ---------------------------------------------------------------- Markov

static void testExactOverflow() {
    // Exact rationals are int64.  A value that no longer fits must be reported
    // as unavailable, never thrown across the API boundary.
    ode::Rational v;
    expect(!geometricPmf(40, Rational(1, 3), &v),
           "a geometric PMF past int64 capacity returns false");
    expect(!geometricCdf(200, Rational(1, 3), &v),
           "a geometric CDF past int64 capacity returns false");
    expect(!binomialCdf(200, 100, Rational(1, 2), &v),
           "a binomial CDF past int64 capacity returns false");
    expect(!negativeBinomialPmf(100, 2, Rational(1, 3), &v),
           "a negative binomial PMF past int64 capacity returns false");
    expect(!hypergeometricPmf(1000, 500, 100, 50, &v),
           "a hypergeometric PMF past int64 capacity returns false");
}

static void testMarkov() {
    using Matrix = std::vector<std::vector<Rational>>;
    // Two-state chain: [[0.7,0.3],[0.4,0.6]] has pi = (4/7, 3/7).
    Matrix chain = {{Rational(7, 10), Rational(3, 10)},
                    {Rational(2, 5), Rational(3, 5)}};
    MarkovChainResult analysis;
    expect(analyzeMarkovChain(chain, &analysis), "the chain is analysed");
    expect(analysis.ok && analysis.stochastic, "the chain is stochastic");
    expect(analysis.unique, "the chain has a unique stationary distribution");
    expect(analysis.stationary.size() == 1, "one stationary distribution");
    expectRational(analysis.stationary[0][0], Rational(4, 7), "pi_1 = 4/7");
    expectRational(analysis.stationary[0][1], Rational(3, 7), "pi_2 = 3/7");

    // A periodic chain [[0,1],[1,0]] is still irreducible with pi=(1/2,1/2).
    Matrix periodic = {{Rational(0), Rational(1)}, {Rational(1), Rational(0)}};
    expect(analyzeMarkovChain(periodic, &analysis), "a periodic chain runs");
    expect(analysis.unique, "the periodic chain has one class");
    expectRational(analysis.stationary[0][0], Rational(1, 2), "pi_1 = 1/2");
    expectRational(analysis.stationary[0][1], Rational(1, 2), "pi_2 = 1/2");

    // A reducible chain with two absorbing states has two closed classes and
    // therefore no unique stationary distribution.
    Matrix reducible = {{Rational(1), Rational(0)}, {Rational(0), Rational(1)}};
    expect(analyzeMarkovChain(reducible, &analysis), "a reducible chain runs");
    expect(!analysis.unique, "two absorbing states are not unique");
    expect(analysis.stationary.size() == 2, "two closed classes");

    Matrix invalid = {{Rational(1, 2), Rational(1, 4)},
                      {Rational(1, 3), Rational(2, 3)}};
    expect(!analyzeMarkovChain(invalid, &analysis),
           "a row that does not sum to one is refused");

    Matrix power;
    expect(markovPower(chain, 2, &power), "matrix power runs");
    // Row 0 after two steps: 0.7*0.7+0.3*0.4 = 0.61 = 61/100.
    expectRational(power[0][0], Rational(61, 100), "P^2[0][0]");
    expect(markovPower(chain, 0, &power), "the zeroth power runs");
    expectRational(power[0][0], Rational(1), "P^0 is the identity");
    expectRational(power[0][1], Rational(0), "P^0 has zero off-diagonal");

    expect(analyzeMarkovChain(periodic, &analysis), "periods are analysed");
    expect(analysis.periods.size() == 1 && analysis.periods[0] == 2,
           "the two-cycle has period two");
    expect(analyzeMarkovChain(chain, &analysis), "aperiodicity is analysed");
    expect(analysis.periods.size() == 1 && analysis.periods[0] == 1,
           "a self-loop makes the class aperiodic");

    // Absorbing chain: transient state 1 moves to absorbing 0 or 2 with 1/2.
    Matrix absorbingChain = {
        {Rational(1), Rational(0), Rational(0)},
        {Rational(1, 2), Rational(0), Rational(1, 2)},
        {Rational(0), Rational(0), Rational(1)}};
    MarkovAbsorptionResult absorption;
    expect(markovAbsorption(absorbingChain, &absorption),
           "the absorbing chain is analysed");
    expect(absorption.absorbing && absorption.transientStates.size() == 1 &&
               absorption.transientStates[0] == 1,
           "state 1 is the only transient state");
    expect(absorption.absorbingStates.size() == 2,
           "states 0 and 2 are absorbing");
    expectRational(absorption.expectedVisits[0][0], Rational(1),
                   "N = (I-Q)^{-1} = 1");
    expectRational(absorption.absorptionProbabilities[0][0], Rational(1, 2),
                   "absorption at 0 has probability 1/2");
    expectRational(absorption.absorptionProbabilities[0][1], Rational(1, 2),
                   "absorption at 2 has probability 1/2");
    expectRational(absorption.expectedSteps[0], Rational(1),
                   "absorption takes one step in expectation");

    // A chain with a closed transient class is not absorbing: (I-Q) is singular.
    Matrix recurrent = {{Rational(0), Rational(1)}, {Rational(1), Rational(0)}};
    expect(markovAbsorption(recurrent, &absorption) && !absorption.absorbing,
           "a recurrent chain reports no absorption block");
}

// ---------------------------------------------------------------- symbolic

static void testSymbolic() {
    // MGF of Bernoulli(p): (1-p) + p e^t.
    const ode::Ex mgf = binomialMgf(1, Rational(1, 2));
    expect(mgf != nullptr, "the binomial MGF is built");
    // MGF evaluated at t = 0 must be 1.
    ode::Ex atZero = ode::simplify(ode::substitute(mgf, "t", ode::Num(0)));
    expect(atZero && atZero->isNum(), "MGF at zero is a number");
    expect(atZero && atZero->isNum() && atZero->num.isOne(),
           "MGF(0) = 1");

    // MGF from an explicit PMF: X in {0,1} with P = (1/2,1/2).
    const ode::Ex built = mgfFromPmf({Rational(0), Rational(1)},
                                     {Rational(1, 2), Rational(1, 2)});
    expect(built != nullptr, "an MGF is built from a PMF");
    expect(mgfFromPmf({Rational(0), Rational(1)},
                      {Rational(1, 2), Rational(1, 4)}) == nullptr,
           "unnormalised weights are refused");
    expect(mgfFromPmf({Rational(0), Rational(1)},
                      {Rational(2), Rational(-1)}) == nullptr,
           "probabilities outside [0,1] are refused");

    // Jacobian of (x^2, x*y) in (x,y) is 2x^2?  det = 2x*y - 0 = 2xy.
    const std::vector<ode::Ex> functions = {
        ode::Pow(ode::Sym("x"), ode::Num(2)),
        ode::Mul(ode::Sym("x"), ode::Sym("y"))};
    const ode::Ex jacobian = jacobianDeterminant(functions, {"x", "y"});
    expect(jacobian != nullptr, "the Jacobian determinant is built");
}

static void testDiscreteLaw() {
    std::vector<Rational> values{Rational(0), Rational(1), Rational(2)};
    std::vector<Rational> probabilities{Rational(1, 4), Rational(1, 2),
                                       Rational(1, 4)};
    DiscreteLawAnalysis law;
    bool overflow = true;
    expect(analyzeDiscreteLaw(values, probabilities, &law, &overflow),
           "the Bin(2, 1/2) table is a valid law");
    expect(!overflow, "a small law does not overflow");
    expectRational(law.mean, Rational(1), "the mean is 1");
    expectRational(law.secondMoment, Rational(3, 2), "E[X^2] is 3/2");
    expectRational(law.thirdMoment, Rational(5, 2), "E[X^3] is 5/2");
    expectRational(law.variance, Rational(1, 2), "the variance is 1/2");

    const ode::Ex mgf =
        discreteMomentGeneratingFunction(values, probabilities);
    expect(mgf != nullptr, "the mgf is built");
    expect(mgf && ode::simplify(ode::substitute(mgf, "t", ode::Num(0)))
                      ->isOne(),
           "M(0) = 1");
    expect(mgf && ode::toPlain(mgf).find("exp(2*t)") != std::string::npos,
           "the mgf carries the exp(2t) term");
    const ode::Ex cgf =
        discreteCumulantGeneratingFunction(values, probabilities);
    expect(cgf && ode::toPlain(cgf).rfind("ln(", 0) == 0,
           "the cgf is the log of the mgf");

    // A degenerate law has a constant mgf.
    std::vector<Rational> point{Rational(3)};
    std::vector<Rational> certain{Rational(1)};
    expect(analyzeDiscreteLaw(point, certain, &law, nullptr),
           "a point mass is a valid law");
    expectRational(law.mean, Rational(3), "the point mass sits at 3");
    expectRational(law.variance, Rational(0), "a point mass has zero variance");
    const ode::Ex constantMgf = discreteMomentGeneratingFunction(
        {Rational(0)}, {Rational(1)});
    expect(constantMgf && constantMgf->isNum() && constantMgf->num.isOne(),
           "a point mass at 0 has M(t) = 1");

    // Invalid laws: empty, mismatched, negative, unnormalised, repeated.
    expect(!analyzeDiscreteLaw({}, {}, &law, nullptr),
           "an empty law is refused");
    expect(!analyzeDiscreteLaw(values, {Rational(1, 2)}, &law, nullptr),
           "a length mismatch is refused");
    expect(!analyzeDiscreteLaw({Rational(0), Rational(1)},
                               {Rational(3, 2), Rational(-1, 2)}, &law,
                               nullptr),
           "a negative probability is refused");
    expect(!analyzeDiscreteLaw({Rational(0), Rational(1)},
                               {Rational(1, 2), Rational(1, 3)}, &law,
                               nullptr),
           "a law whose mass is not one is refused");
    expect(!analyzeDiscreteLaw({Rational(0), Rational(0)},
                               {Rational(1, 2), Rational(1, 2)}, &law,
                               nullptr),
           "a repeated value is refused");
    expect(!discreteMomentGeneratingFunction({}, {}),
           "an invalid law has no mgf");

    // A product beyond int64 is reported as overflow, not wrapped.
    overflow = false;
    const Rational huge(9223372036854775783LL, 1);
    expect(!analyzeDiscreteLaw({huge, Rational(0)},
                               {Rational(1, 2), Rational(1, 2)}, &law,
                               &overflow) &&
               overflow,
           "an overflowing third moment is reported as overflow");
}

static void testMoreDistributionKernels() {
    // Laplace: density and CDF are elementary and symmetric about the location.
    expectNear(infinit::probability::laplacePdf(0.0, 0.0, 1.0), 0.5, 1e-15,
               "laplace density at the centre is 1/(2b)");
    expectNear(infinit::probability::laplacePdf(1.0, 0.0, 1.0),
               0.5 / std::exp(1.0), 1e-15, "laplace density at 1 is 1/(2e)");
    expectNear(infinit::probability::laplacePdf(-1.0, 0.0, 1.0),
               infinit::probability::laplacePdf(1.0, 0.0, 1.0), 1e-15,
               "the laplace density is symmetric");
    expectNear(infinit::probability::laplaceCdf(0.0, 0.0, 1.0), 0.5, 1e-15,
               "the laplace CDF at the centre is 1/2");
    expectNear(infinit::probability::laplaceCdf(1.0, 0.0, 1.0),
               1.0 - 0.5 / std::exp(1.0), 1e-15,
               "the laplace CDF at 1 is 1 - 1/(2e)");
    expect(std::isnan(infinit::probability::laplaceCdf(0.0, 0.0, 0.0)),
           "a zero laplace scale is refused");

    // Pareto: the log-form density keeps a far tail representable.
    expectNear(infinit::probability::paretoPdf(2.0, 1.0, 3.0), 3.0 / 16.0,
               1e-15, "pareto density at 2 is 3/16");
    expectNear(infinit::probability::paretoPdf(1e6, 1.0, 3.0), 3e-18, 1e-9,
               "the pareto density keeps its far tail");
    expectNear(infinit::probability::paretoCdf(2.0, 1.0, 3.0), 0.875, 1e-15,
               "pareto CDF at 2 is 7/8");
    expect(infinit::probability::paretoPdf(0.5, 1.0, 3.0) == 0.0,
           "the pareto density is zero below the support");
    expect(infinit::probability::paretoCdf(0.5, 1.0, 3.0) == 0.0,
           "the pareto CDF is zero below the support");
    expect(std::isnan(infinit::probability::paretoCdf(1.0, 0.0, 3.0)),
           "a zero pareto scale is refused");

    // Quantiles invert their CDFs; a round-trip is the independent check.
    for (const double p : {0.01, 0.25, 0.5, 0.75, 0.99}) {
        const double exponential =
            infinit::probability::exponentialQuantile(p, 2.0);
        expectNear(infinit::probability::exponentialCdf(exponential, 2.0), p,
                   1e-12, "exponential quantile inverts its CDF");

        const double weibull =
            infinit::probability::weibullQuantile(p, 3.0, 2.0);
        expectNear(infinit::probability::weibullCdf(weibull, 3.0, 2.0), p,
                   1e-12, "weibull quantile inverts its CDF");

        const double lognormal =
            infinit::probability::lognormalQuantile(p, 0.5, 0.75);
        expectNear(infinit::probability::lognormalCdf(lognormal, 0.5, 0.75), p,
                   1e-12, "lognormal quantile inverts its CDF");

        const double cauchy =
            infinit::probability::cauchyQuantile(p, 1.0, 2.0);
        expectNear(infinit::probability::cauchyCdf(cauchy, 1.0, 2.0), p, 1e-12,
                   "cauchy quantile inverts its CDF");

        const double laplace =
            infinit::probability::laplaceQuantile(p, 1.0, 2.0);
        expectNear(infinit::probability::laplaceCdf(laplace, 1.0, 2.0), p,
                   1e-12, "laplace quantile inverts its CDF");

        const double pareto =
            infinit::probability::paretoQuantile(p, 3.0, 2.5);
        expectNear(infinit::probability::paretoCdf(pareto, 3.0, 2.5), p, 1e-12,
                   "pareto quantile inverts its CDF");
    }
    expectNear(infinit::probability::laplaceQuantile(0.75, 0.0, 1.0),
               std::log(2.0), 1e-15, "the laplace upper quartile is ln 2");
    expectNear(infinit::probability::paretoQuantile(0.5, 1.0, 3.0),
               std::cbrt(2.0), 1e-15, "the pareto median is 2^(1/3)");
    expectNear(infinit::probability::exponentialQuantile(0.5, 2.0),
               0.5 * std::log(2.0), 1e-15,
               "the exponential median is ln(2)/rate");

    // Out-of-range probabilities and parameters are refused, not clamped.
    expect(std::isnan(infinit::probability::cauchyQuantile(0.0, 0.0, 1.0)),
           "the cauchy quantile at 0 is refused");
    expect(std::isnan(infinit::probability::exponentialQuantile(1.0, 1.0)),
           "the exponential quantile at 1 is refused");
    expect(std::isnan(infinit::probability::weibullQuantile(0.5, 0.0, 1.0)),
           "a zero weibull shape is refused");
    expect(std::isnan(infinit::probability::lognormalQuantile(0.5, 0.0, -1.0)),
           "a negative lognormal sigma is refused");
}

int main() {
    testConditioning();
    testDiscretePmf();
    testMoments();
    testContinuous();
    testStatistics();
    testExactOverflow();
    testMarkov();
    testMoreDistributionKernels();
    testDiscreteLaw();
    testSymbolic();
    if (failures == 0) {
        std::cout << "probability_test: all checks passed\n";
        return 0;
    }
    std::cout << "probability_test: " << failures << " failure(s)\n";
    return 1;
}
