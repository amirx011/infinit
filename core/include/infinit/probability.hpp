// Infinit Lab — exact and certified probability & statistics.
// SPDX-License-Identifier: Apache-2.0
//
// Exact Rational is used wherever the answer is rational (conditioning,
// discrete PMFs/CDFs for small parameters, Markov stationary distributions).
// Continuous CDFs and p-values are numerical by nature and are returned as
// labelled doubles; callers must present them as numeric, never as a closed
// form.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "foundation/expression/expr.hpp"

namespace infinit {
namespace probability {

using ode::Rational;

// ---------------------------------------------------------------- conditioning

bool totalProbability(const std::vector<Rational>& priors,
                      const std::vector<Rational>& conditionals,
                      Rational* out);

bool bayesPosterior(const std::vector<Rational>& priors,
                    const std::vector<Rational>& likelihoods,
                    std::vector<Rational>* posterior);

bool independent(const Rational& p_a, const Rational& p_b,
                 const Rational& p_ab, bool* out);

// ---------------------------------------------------------------- joint PMF

// A joint pmf over the grid xValues x yValues; probabilities[i][j] is
// P(X = xValues[i], Y = yValues[j]).  The grid is capped at 12 x 12 cells so the
// printed tables stay readable, labels must be distinct, entries must be
// non-negative rationals and their total must be exactly one.
struct JointPmfTable {
    std::vector<Rational> xValues;
    std::vector<Rational> yValues;
    std::vector<std::vector<Rational>> probabilities;
};

struct JointPmfAnalysis {
    std::vector<Rational> xMarginal;
    std::vector<Rational> yMarginal;
    Rational expectedX;
    Rational expectedY;
    Rational varianceX;
    Rational varianceY;
    Rational covariance;
    bool independent{false};
    // First cell where P(X=x, Y=y) differs from the product of the marginals;
    // -1 when the variables are independent.  The pair is the witness the
    // topic prints and re-checks.
    int witnessX{-1};
    int witnessY{-1};
    Rational witnessJoint;
    Rational witnessProduct;
};

bool analyzeJointPmf(const JointPmfTable& table, JointPmfAnalysis* out);

// Covariance is exact; the correlation needs a square root, so it is returned
// as a double and is refused when either variance is zero.
bool jointCorrelation(const JointPmfAnalysis& analysis, double* out);

// ---------------------------------------------------------- discrete laws

// A finite discrete law: values[i] carries probabilities[i].  The lists must
// have equal length (at most 64 points), distinct values, non-negative
// probabilities and a total of exactly one.  Moments are accumulated in exact
// rational arithmetic; an int64 overflow is reported through `overflow` instead
// of returning a wrapped moment.
struct DiscreteLawAnalysis {
    Rational mean;
    Rational secondMoment;
    Rational thirdMoment;
    Rational variance;
};

bool analyzeDiscreteLaw(const std::vector<Rational>& values,
                        const std::vector<Rational>& probabilities,
                        DiscreteLawAnalysis* out, bool* overflow = nullptr);

// M(t) = sum p_i exp(t x_i) and K(t) = ln M(t), kept symbolic so the caller can
// print the law's generating functions.  Both return nullptr when the law is
// invalid (the moment analysis above states the same conditions).
ode::Ex discreteMomentGeneratingFunction(
    const std::vector<Rational>& values,
    const std::vector<Rational>& probabilities);
ode::Ex discreteCumulantGeneratingFunction(
    const std::vector<Rational>& values,
    const std::vector<Rational>& probabilities);

// ---------------------------------------------------------------- discrete PMF

bool binomialPmf(int n, int k, const Rational& p, Rational* out);
bool binomialCdf(int n, int k, const Rational& p, Rational* out);
bool geometricPmf(int k, const Rational& p, Rational* out);
bool geometricCdf(int k, const Rational& p, Rational* out);
// X = number of failures before r successes.
bool negativeBinomialPmf(int failures, int successes, const Rational& p,
                         Rational* out);
bool hypergeometricPmf(int population, int successes, int draws,
                       int observed, Rational* out);

// Exact mean/variance with the shape moments that follow from them.  The
// rational families keep mean and variance as exact Rational values; the
// skewness and excess kurtosis are real numbers and are reported as doubles.
struct MomentSummary {
    bool ok{false};
    bool exact{false};
    Rational meanExact;
    Rational varianceExact;
    double mean{0.0};
    double variance{0.0};
    double skewness{0.0};
    double excessKurtosis{0.0};
};

MomentSummary binomialMoments(int n, const Rational& p);
MomentSummary geometricMoments(const Rational& p);
MomentSummary negativeBinomialMoments(int successes, const Rational& p);
MomentSummary poissonMoments(double lambda);
MomentSummary normalMoments(double mean, double sd);
MomentSummary exponentialMoments(double rate);

// Log-space PMFs for large n.  Return -infinity outside the support.
double logBinomialPmf(int n, int k, double p);
double logPoissonPmf(int k, double lambda);
double poissonPmf(int k, double lambda);
double poissonCdf(int k, double lambda);

// Numeric CDFs for the discrete laws.  The exact rational path stops fitting
// long before the probability does, so these evaluate through the regularized
// incomplete beta function (or a log-sum-exp recurrence) instead of summing
// underflowed PMF terms.  NaN means the arguments are outside the support.
double binomialCdfNumeric(int n, int k, double p);
double negativeBinomialCdfNumeric(int failures, int successes, double p);
double hypergeometricCdfNumeric(int population, int successes, int draws,
                                int observed);

// ------------------------------------------------------------ continuous CDFs

double normalPdf(double x, double mean = 0.0, double sd = 1.0);
double normalCdf(double x, double mean = 0.0, double sd = 1.0);
double normalQuantile(double p, double mean = 0.0, double sd = 1.0);

double regularizedIncompleteGamma(double a, double x);
double regularizedIncompleteBeta(double x, double a, double b);

double exponentialPdf(double x, double rate);
double exponentialCdf(double x, double rate);
double gammaPdf(double x, double shape, double rate);
double gammaCdf(double x, double shape, double rate);
double betaPdf(double x, double a, double b);
double betaCdf(double x, double a, double b);
double chiSquarePdf(double x, double df);
double chiSquareCdf(double x, double df);
double studentTPdf(double x, double df);
double studentTCdf(double x, double df);
double fPdf(double x, double df1, double df2);
double fCdf(double x, double df1, double df2);

// Studentized range distribution for `groups` means and `df` error degrees of
// freedom, used by the Tukey HSD post-hoc comparisons.  Forty-node
// Gauss-Legendre quadrature in both integrals; the absolute error is below
// 1e-8 over the usual range.
double studentizedRangeCdf(double q, int groups, double df);
double studentizedRangeQuantile(double p, int groups, double df);
double weibullPdf(double x, double shape, double scale);
double weibullCdf(double x, double shape, double scale);
double lognormalPdf(double x, double mu, double sigma);
double lognormalCdf(double x, double mu, double sigma);
double cauchyPdf(double x, double location, double scale);
double cauchyCdf(double x, double location, double scale);
double uniformPdf(double x, double a, double b);
double uniformCdf(double x, double a, double b);
double laplacePdf(double x, double location, double scale);
double laplaceCdf(double x, double location, double scale);
/// Pareto with the shape-first convention used in every textbook: `scale` is
/// the support minimum x_m > 0 and `shape` is the tail exponent alpha > 0.
double paretoPdf(double x, double scale, double shape);
double paretoCdf(double x, double scale, double shape);

double exponentialQuantile(double p, double rate);
double weibullQuantile(double p, double shape, double scale);
double lognormalQuantile(double p, double mu, double sigma);
double cauchyQuantile(double p, double location, double scale);
double laplaceQuantile(double p, double location, double scale);
double paretoQuantile(double p, double scale, double shape);
double gammaQuantile(double p, double shape, double rate);
double betaQuantile(double p, double a, double b);
double chiSquareQuantile(double p, double df);
double studentTQuantile(double p, double df);
double fQuantile(double p, double df1, double df2);

// ---------------------------------------------------------------- statistics

struct WelfordStats {
    std::size_t n{0};
    double mean{0.0};
    double m2{0.0};
    double minimum{0.0};
    double maximum{0.0};
    bool has_values{false};

    void push(double x);
    double sampleVariance() const;
    double populationVariance() const;
    double sampleSd() const;
};

struct WelfordBivariate {
    std::size_t n{0};
    double meanX{0.0};
    double meanY{0.0};
    double m2X{0.0};
    double m2Y{0.0};
    double cXY{0.0};

    void push(double x, double y);
    double sampleVarianceX() const;
    double sampleVarianceY() const;
    double sampleCovariance() const;
    double correlation() const;
};

double pearsonCorrelation(const std::vector<double>& x,
                          const std::vector<double>& y);
double spearmanCorrelation(const std::vector<double>& x,
                           const std::vector<double>& y);

struct RegressionResult {
    bool ok{false};
    // Empty unless the design matrix is rank-deficient; then it carries the
    // structured code the caller should report instead of a generic failure.
    std::string failure;
    std::vector<double> coefficients; // intercept first
    std::vector<double> standardErrors;
    double rSquared{0.0};
    double residualStandardError{0.0};
    std::size_t observations{0};
};

bool simpleLinearRegression(const std::vector<double>& x,
                            const std::vector<double>& y,
                            RegressionResult* out);

// Exact ordinary least squares for rational data: y = intercept + slope x,
// with R^2 = Sxy^2 / (Sxx Syy).  Refuses a constant x vector (Sxx = 0) and a
// constant y vector (R^2 is undefined).
bool exactLinearRegression(const std::vector<Rational>& x,
                           const std::vector<Rational>& y, Rational* slope,
                           Rational* intercept, Rational* rSquared);

// X rows are observations, columns are predictors (an intercept is added).
bool multipleLinearRegression(const std::vector<std::vector<double>>& x,
                              const std::vector<double>& y,
                              RegressionResult* out);

struct TestResult {
    bool ok{false};
    double statistic{0.0};
    double pValue{0.0};
    double degreesOfFreedom{0.0};
    double estimate{0.0};
    double standardError{0.0};
};

bool zTest(const std::vector<double>& sample, double nullMean, double sigma,
           TestResult* out);
bool oneSampleTTest(const std::vector<double>& sample, double nullMean,
                    TestResult* out);
bool twoSampleTTest(const std::vector<double>& a, const std::vector<double>& b,
                    bool paired, TestResult* out);
/// Two-sample t-test assuming equal population variances: the pooled standard
/// deviation and n1+n2-2 degrees of freedom.
bool pooledTTest(const std::vector<double>& a, const std::vector<double>& b,
                 TestResult* out);
bool chiSquareGoodnessOfFit(const std::vector<double>& observed,
                            const std::vector<double>& expected,
                            TestResult* out);
bool chiSquareIndependence(const std::vector<std::vector<double>>& table,
                           TestResult* out);
bool oneWayAnova(const std::vector<std::vector<double>>& groups,
                 TestResult* out);
bool confidenceIntervalMean(const std::vector<double>& sample,
                            double confidence, double* lower, double* upper);
/// Mean interval with a known population standard deviation (normal critical
/// value instead of Student's t).
bool confidenceIntervalMeanKnownSigma(const std::vector<double>& sample,
                                      double sigma, double confidence,
                                      double* lower, double* upper);

enum class ProportionIntervalMethod { Wald, Wilson, ClopperPearson };

/// Interval for a binomial proportion from `successes` out of `trials`.
bool confidenceIntervalProportion(int successes, int trials,
                                  double confidence,
                                  ProportionIntervalMethod method,
                                  double* lower, double* upper);

/// Chi-square interval for the variance of a normal sample.
bool confidenceIntervalVariance(const std::vector<double>& sample,
                                double confidence, double* lower, double* upper);

/// Welch interval for the difference of two means; `degreesOfFreedom` carries
/// the Welch–Satterthwaite value that was used.
bool confidenceIntervalMeanDifference(const std::vector<double>& a,
                                      const std::vector<double>& b,
                                      double confidence, double* lower,
                                      double* upper,
                                      double* degreesOfFreedom = nullptr);

// ---------------------------------------------------------------- Markov chains

struct MarkovChainResult {
    bool ok{false};
    bool stochastic{false};
    bool unique{false};
    std::vector<std::vector<Rational>> stationary; // one per closed class
    std::vector<std::vector<int>> closedClasses;
    std::vector<int> periods; // aligned with closedClasses
};

bool analyzeMarkovChain(const std::vector<std::vector<Rational>>& transition,
                        MarkovChainResult* out);

bool markovPower(const std::vector<std::vector<Rational>>& transition,
                 int steps, std::vector<std::vector<Rational>>* out);

struct MarkovAbsorptionResult {
    bool ok{false};
    bool absorbing{false};
    std::vector<int> transientStates;
    std::vector<int> absorbingStates;
    // N = (I-Q)^{-1}: expected visits to each transient state.
    std::vector<std::vector<Rational>> expectedVisits;
    // B = N R: absorption probabilities, transient rows, absorbing columns.
    std::vector<std::vector<Rational>> absorptionProbabilities;
    std::vector<Rational> expectedSteps;
};

bool markovAbsorption(const std::vector<std::vector<Rational>>& transition,
                      MarkovAbsorptionResult* out);

// ---------------------------------------------------------------- symbolic hooks

ode::Ex jacobianDeterminant(const std::vector<ode::Ex>& functions,
                            const std::vector<std::string>& variables);
ode::Ex mgfFromPmf(const std::vector<Rational>& values,
                   const std::vector<Rational>& probabilities);
ode::Ex binomialMgf(int n, const Rational& p);

} // namespace probability
} // namespace infinit
