// infinit — discrete mathematics and probability workbenches: declarations shared inside the topics_discrete domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "workbenches/discrete_probability/topics_discrete.hpp"

#include "foundation/presentation/topic_common.hpp"
#include "foundation/numeric/numeric.hpp"
#include "analysis/special_functions/special_functions.hpp"
#include "analysis/calculus/calculus_ext.hpp"

#include "infinit/discrete.hpp"
#include "infinit/probability.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

using infinit::discrete::Congruence;

using infinit::discrete::ClosedForm;

using infinit::discrete::TruthTable;

using infinit::discrete::WeightedEdge;

using infinit::discrete::GroupTable;

using infinit::discrete::GroupAxiomWitness;

using infinit::discrete::Permutation;

using infinit::probability::DiscreteLawAnalysis;

using infinit::probability::analyzeDiscreteLaw;

using infinit::probability::discreteMomentGeneratingFunction;

using infinit::probability::discreteCumulantGeneratingFunction;

using infinit::probability::JointPmfTable;

using infinit::probability::JointPmfAnalysis;

using infinit::probability::analyzeJointPmf;

using infinit::probability::jointCorrelation;

using infinit::probability::MarkovChainResult;

using infinit::probability::MomentSummary;

using infinit::probability::RegressionResult;

using infinit::probability::TestResult;

using infinit::probability::WelfordStats;

Result baseResult(const std::string& typeId);

Result codedFailure(const std::string& code);

void answerExact(Result& r, const Rational& value, const std::string& latex);

void answerText(Result& r, const std::string& plain, const std::string& latex);

void answerNumeric(Result& r, double value, const std::string& latex);

std::string trimCopy(std::string s);

std::string lowerCopy(std::string s);

bool parseDoubleToken(const std::string& text, double* out);

std::vector<std::string> splitOn(const std::string& text, char a, char b);

bool parseExactInteger(const std::string& text, long long* out);

bool parseRationalToken(const std::string& token, Rational* out);

bool parseRationalList(const std::string& text, std::vector<Rational>* out);

bool parseDoubleList(const std::string& text, std::vector<double>* out);

bool parseIntList(const std::string& text, std::vector<long long>* out);

bool parse01Matrix(const std::string& text, std::vector<std::vector<int>>* out);

bool parseTable(const std::string& text, std::vector<std::vector<double>>* out);

struct EdgeSpec {
    int from{0};
    int to{0};
    long long weight{1};
};

bool parseEdges(const std::string& text, std::vector<EdgeSpec>* out);

bool intParam(const TopicRequest& req, const std::string& key, long long fallback,
              long long* out);

// Portable 128-bit helpers for workbenches that need exact products wider than
// 64 bits; MSVC has no __int128.
void multiplyUnsigned64To128(unsigned long long a, unsigned long long b,
                             unsigned long long* high,
                             unsigned long long* low);
void multiplySigned64To128(long long a, long long b,
                           unsigned long long* high,
                           unsigned long long* low);
bool multiplyU128ByU64(unsigned long long aHigh, unsigned long long aLow,
                       unsigned long long factor,
                       unsigned long long* high, unsigned long long* low);

// Hyndman–Fan quantile definitions 1–9.  The names match the methods NumPy
// exposes, so the oracle can compare them one-to-one.
enum class QuantileMethod {
    InvertedCdf,
    AveragedInvertedCdf,
    ClosestObservation,
    InterpolatedInvertedCdf,
    Hazen,
    Weibull,
    Linear,
    MedianUnbiased,
    NormalUnbiased,
};

bool parseQuantileMethod(const std::string& raw, QuantileMethod* out);

double quantileSorted(const std::vector<double>& sorted, double p,
                      QuantileMethod method);

double quantileType7(const std::vector<double>& sorted, double p);

std::string joinRationals(const std::vector<Rational>& values);

std::string decimalText(double value);

std::string exponentText(double value);

bool isIntegerText(const std::string& text);

std::string powerPlain(const std::string& exponent);

std::string powerLatex(const std::string& exponent);

std::string logPlainBody(int power);

std::string logLatexBody(int power);

std::string growthPlain(const std::string& exponent, int logPower);

std::string growthLatex(const std::string& exponent, int logPower);

int growthCase(double p, double star);

bool parseSingleInteger(const std::string& text, long long minimum,
                        long long* out);

std::string rationalText(const Rational& value);

std::string subproblemPlain(const Rational& shrink);

// The growth certificate samples T(b^m) and checks that T(n) divided by the
// predicted order settles to a constant.  The recurrence itself is iterated
// from T(1) = 1; the check is skipped when the values leave the double range.
struct GrowthSample {
    bool available{false};
    bool stable{false};
};

GrowthSample sampleMasterGrowth(long long a, long long b, const Rational& p,
                                int logPower, int theoremCase, double star);

GrowthSample sampleAkraGrowth(const std::vector<long long>& coefficients,
                              const std::vector<Rational>& shrink,
                              const Rational& p, int logPower, int theoremCase,
                              double star);

void addGrowthAnswer(Result& r, int theoremCase, const std::string& exponent,
                     int logPower, const std::string& comparison);

Result masterTheoremTopic(const TopicRequest& req);

Result akraBazziTopic(const TopicRequest& req);

Result combinationsTopic(const TopicRequest& req);

Result permutationsTopic(const TopicRequest& req);

Result derangementsTopic(const TopicRequest& req);

bool stirlingRows(long long n, long long columns, bool first,
                  bool unsignedKind,
                  std::vector<std::vector<long long>>* table);

Result stirlingTopic(const TopicRequest& req);

Result bellTopic(const TopicRequest& req);

Result catalanTopic(const TopicRequest& req);

std::vector<long long> canonicalFerrersPartition(long long n,
                                                const std::string& restriction,
                                                long long k);

long long brutePartitions(long long n, long long maxPart, int mode);

Result partitionsTopic(const TopicRequest& req);

Result recurrenceTopic(const TopicRequest& req);

std::string gfRationalText(const Rational& value);

std::string gfPolynomialText(const std::vector<Rational>& p,
                             const std::string& variable = "x");

std::string gfRecurrenceText(const std::vector<Rational>& coefficients);

std::string gfInitialText(const std::vector<Rational>& initial);

std::vector<Rational> gfSeriesCoefficients(const std::vector<Rational>& p,
                                           const std::vector<Rational>& q,
                                           std::size_t count);

void gfPartialFractionText(
    const std::vector<infinit::discrete::PartialFractionTerm>& terms,
    std::string* out);

Result genfuncTopic(const TopicRequest& req);

std::string groupTitle(const GroupTable& table);

std::string groupElementList(const GroupTable& table,
                             const std::vector<int>& elements);

std::string groupCayleyText(const GroupTable& table);

std::string groupOrderText(const GroupTable& table);

int groupCyclicGenerator(const GroupTable& table);

std::string groupStructureText(const GroupTable& table);

Permutation groupPower(const Permutation& permutation, int exponent);

bool groupIsIdentity(const Permutation& permutation);

std::vector<int> groupPrimeDivisors(int n);

int groupIndexOfLabel(const GroupTable& table, const std::string& token);

bool groupParseGenerators(const GroupTable& table, const std::string& text,
                          std::vector<int>* generators);

Result groupTopic(const TopicRequest& req);

Result crtTopic(const TopicRequest& req);

Result modInverseTopic(const TopicRequest& req);

unsigned long long magnitude64(long long v);

std::string linearTerm(long long base, bool negative,
                       unsigned long long magnitude);

Result gcdTopic(const TopicRequest& req);
Result finiteFieldTopic(const TopicRequest& req);

Result booleanTopic(const TopicRequest& req);

std::string renderDistanceRow(const std::vector<long long>& row, bool latex);

Result graphPathsTopic(const TopicRequest& req);

Result graphStructureTopic(const TopicRequest& req);

bool parseEvidenceRounds(const std::string& text, std::size_t hypotheses,
                         std::vector<std::vector<Rational>>* rounds);

Result bayesTopic(const TopicRequest& req);

Result totalProbabilityTopic(const TopicRequest& req);

Result numericDistribution(Result& r, const std::string& label, double value);

bool parseBooleanText(const std::string& text, bool* out);

Result normalApproximation(Result& r, const TopicRequest& req, double mean,
                           double sd, long long k);

double logChooseD(int n, int k);

double binomialPmfNumeric(int n, int k, double p);

double geometricPmfNumeric(int k, double p);

double geometricCdfNumeric(int k, double p);

double negativeBinomialPmfNumeric(int failures, int successes, double p);

double hypergeometricPmfNumeric(int population, int successes, int draws,
                                int observed);

bool exactNegativeBinomialCdf(int failures, int successes, const Rational& p,
                              Rational* out);

bool exactHypergeometricCdf(int population, int successes, int draws,
                            int observed, Rational* out);

Result exactDistribution(Result& r, const std::string& label,
                         const Rational& value);

Result exactMoment(Result& r, const std::string& label, const Rational& value);

Result numericMoment(Result& r, const std::string& label, double value);

Result binomialTopic(const TopicRequest& req);

Result geometricTopic(const TopicRequest& req);

Result negativeBinomialTopic(const TopicRequest& req);

Result hypergeometricTopic(const TopicRequest& req);

Result poissonTopic(const TopicRequest& req);

Result continuousAnswer(Result& r, double value, const std::string& latex,
                        bool isProbability);

enum class ContinuousKind {
    Pdf,
    Cdf,
    Quantile,
    Survival,
    Mean,
    Variance,
    Mgf,
    Interval
};

bool parseContinuousKind(const std::string& text, ContinuousKind* out);

bool continuousInputValid(ContinuousKind kind, double x);

Result continuousKindAnswer(Result& r, ContinuousKind kind, double pdf,
                            double cdf, double quantile,
                            const std::string& pdfLatex,
                            const std::string& cdfLatex,
                            const std::string& quantileLatex);

std::string continuousArg(double x);

Result continuousExtraAnswer(Result& r, const TopicRequest& req,
                             ContinuousKind kind, double x, double mean,
                             double variance,
                             const std::function<double(double)>& cdf,
                             const std::function<double(double)>& mgf,
                             const std::string& at);

std::string continuousArg(double x);

Result normalTopic(const TopicRequest& req);

Result gammaTopic(const TopicRequest& req);

Result betaTopic(const TopicRequest& req);

Result chiSquareTopic(const TopicRequest& req);

Result studentTTopic(const TopicRequest& req);

Result fTopic(const TopicRequest& req);

Result describeTopic(const TopicRequest& req);

Result correlationTopic(const TopicRequest& req);

Result regressionTopic(const TopicRequest& req);

// ------------------------------------------------------------ hypothesis tests
enum class TestSide { TwoSided, Less, Greater };

bool parseTestSide(const TopicRequest& req, TestSide* out);

std::string sideName(TestSide side);

double sidedPValue(const TestResult& test, TestSide side, bool normal);

Result testAnswer(Result& r, const TestResult& test, const std::string& statisticName,
                  bool symmetric = false,
                  TestSide side = TestSide::TwoSided, bool normal = false,
                  double alpha = 0.05,
                  const std::vector<std::string>& extras = {});

std::string effectMagnitude(double d);

void addEffectSize(Result& r, double d, double totalSize, double statistic);

void addPower(Result& r, double d, double n, TestSide side, double alpha,
              bool twoSample);

bool sampleEffectSize(const std::vector<double>& sample, double nullMean,
                      double* d);

bool pooledEffectSize(const std::vector<double>& a, const std::vector<double>& b,
                      double* d);

Result zTestTopic(const TopicRequest& req);

Result tTestOneTopic(const TopicRequest& req);

Result tTestTwoTopic(const TopicRequest& req);

Result chiSquareGofTopic(const TopicRequest& req);

Result anovaTopic(const TopicRequest& req);

Result confidenceIntervalTopic(const TopicRequest& req);

Result markovTopic(const TopicRequest& req);

Result mgfTopic(const TopicRequest& req);

Result isPrimeTopic(const TopicRequest& req);

Result factorizeTopic(const TopicRequest& req);

Result eulerPhiTopic(const TopicRequest& req);

std::string relationMatrixText(const std::vector<std::vector<int>>& m);

std::string relationSetText(const std::vector<int>& values);

Result relationTopic(const TopicRequest& req);

Result chiSquareIndependenceTopic(const TopicRequest& req);

std::string jointRationalText(const Rational& value);

std::string jointValueText(const std::vector<Rational>& values);

std::string jointRowText(const std::vector<Rational>& values);

std::string jointMatrixText(
    const std::vector<std::vector<Rational>>& matrix);

std::string jointConditionalText(const std::vector<Rational>& values,
                                 const std::vector<Rational>& probabilities);

double jointEvalAt(const Ex& expression, const Rational& x,
                   const Rational& y, bool* ok);

bool jointExactPolynomial(const Ex& expression, const Rational& x,
                          const Rational& y, Rational* out);

Result jointTopic(const TopicRequest& req);

std::string expectationRationalText(const Rational& value);

bool expectationSymbolsAllowed(
    const Ex& expression, std::initializer_list<const char*> allowed);

bool expectationParseFormula(const std::string& text,
                             std::initializer_list<const char*> allowed,
                             Ex* out);

bool expectationDefiniteIntegral(const Ex& integrand, const Rational& a,
                                 const Rational& b, Ex* out);

bool expectationQuadrature(const Ex& f, const Rational& a, const Rational& b,
                           double t, double* out);

bool expectationExactPolynomial(const Ex& expression, const std::string& var,
                                const Rational& at, Rational* out);

double expectationEval(const Ex& expression, double t, bool* ok);

bool expectationCgfDerivatives(const Ex& cgf, double* first, double* second);

bool expectationPmfMgfValue(const std::vector<Rational>& values,
                            const std::vector<Rational>& probabilities, double t,
                            double* out);

Result expectationTopic(const TopicRequest& req);

//
// Distribution families that Phase 2 groups together but that are not a single
// named workbench of their own: uniform (continuous and discrete),
// exponential, Weibull, lognormal, Cauchy, Laplace, Pareto, multinomial and the
// bivariate normal.  A moment that is rational in the parameters stays exact;
// a moment that needs the gamma function or exp is printed with its formula and
// a certificate, never labelled exact.

// ------------------------------------------------------ more distributions
enum class MoreFamily {
    Uniform,
    UniformDisc,
    Exponential,
    Weibull,
    Lognormal,
    Cauchy,
    Laplace,
    Pareto,
    Multinomial,
    BivariateNormal,
};

enum class MoreTask { Density, Cdf, Moments, Quantile, Memoryless, Relations };

bool moreParseFamily(const std::string& text, MoreFamily* out);

bool moreParseTask(const std::string& text, MoreTask* out);

std::string moreRationalText(const Rational& value);

bool morePdfCdfCheck(const std::function<double(double)>& pdf,
                     const std::function<double(double)>& cdf, double from,
                     double to, double* integralOut, double* deltaOut);

void moreAddPdfCdfCertificate(Result& r,
                              const std::function<double(double)>& pdf,
                              const std::function<double(double)>& cdf,
                              double from, double to);

void moreAddPmfSumCertificate(Result& r,
                              const std::function<double(double)>& pmf,
                              const std::function<double(double)>& cdf,
                              long long from, long long to);

void moreAddLawStep(Result& r, const std::string& law, const std::string& noteKey);

Result moreExactMoments(Result& r,
                        const std::vector<std::pair<std::string, Rational>>& pairs,
                        const Rational& second, const Rational& mean,
                        const Rational& variance);

void moreAddMeanTailCheck(Result& r,
                          const std::function<double(double)>& survival,
                          const std::function<double(double)>& cdf,
                          double rightEdge, double leftEdge, double mean);

Result moreMultinomialTopic(const TopicRequest& req, MoreTask task);

Result moreBivariateNormalTopic(const TopicRequest& req, MoreTask task);

Result moreRelationsTopic(Result& r, const TopicRequest& req);

Result moreUnivariateTopic(Result& r, const TopicRequest& req, MoreFamily family,
                           MoreTask task);

Result moreMultinomialTopic(const TopicRequest& req, MoreTask task);

Result moreBivariateNormalTopic(const TopicRequest& req, MoreTask task);

Result moreRelationsTopic(Result& r, const TopicRequest& req);

Result moreDistributionsTopic(const TopicRequest& req);

//
// Point estimation: the method of moments, maximum likelihood, the bias and
// mean squared error of an estimator, Fisher information, the Cramér–Rao
// bound and the sufficiency factorisation.  Everything that stays rational in
// the parameters is reported as an exact fraction, and each certificate is
// recomputed through a second route: the score from the likelihood, Fisher
// information from the law itself, and the factorisation ratio from the data
// as well as from the sufficient statistic.
enum class EstFamily { Normal, Exponential, Bernoulli, Poisson, Uniform };

enum class EstParam { Mean, Variance, Rate, Prob, Upper };

enum class EstTask { Moments, Mle, Bias, Fisher, Crlb, Sufficiency };

bool estParseFamily(const std::string& text, EstFamily* out);

bool estParseParam(const std::string& text, EstParam* out);

bool estParseTask(const std::string& text, EstTask* out);

std::string estText(const Rational& value);

struct EstSample {
    long long n{0};
    std::vector<double> values;
    Rational sum;
    Rational sumSquares;
    Rational mean;
    Rational ss;
    Rational minValue;
    Rational maxValue;
};

bool estBuildSample(const std::vector<Rational>& data, EstSample* out);

/// The estimator and its sampling distribution as exact rational functions of
/// the estimated parameter.  A "regular" family has a fixed support, so the
/// Cramér–Rao bound applies; the uniform on [0, θ] does not.
struct EstModel {
    EstFamily family{EstFamily::Normal};
    EstParam param{EstParam::Mean};
    bool ok{false};
    bool regular{true};
    bool continuous{true};
    bool fisherAvailable{true};
    bool scoreAvailable{true};
    bool hasUnbiasedVariance{false};
    bool boundary{false};
    bool momentsFeasible{true};
    Rational estimate;
    Rational mom;
    Rational expectation;
    Rational bias;
    Rational variance;
    Rational mse;
    Rational fisher;
    Rational crlb;
    Rational unbiasedVariance;
    Rational statistic;
    std::string symbol;
    std::string estimator;
    std::string estimatorPlain;
    std::string statisticText;
    std::string scoreText;
    std::function<double(double)> score;
    std::function<double(double, double)> logDensity;
    std::function<double(double, double)> logFactor;
    std::function<double(double)> pdf;
    std::function<double(long long)> pmf;
    double lo{0.0};
    double hi{0.0};
    long long kLo{0};
    long long kHi{0};
};

Rational estFittedMean(EstFamily family, const Rational& theta);

bool estBuildModel(EstFamily family, EstParam param, const EstSample& s,
                   EstModel* out);

bool estScoreVariance(const EstModel& m, double* out);

void estAddSampleStep(Result& r, const EstSample& s);

std::string estHat(const EstModel& m, const std::string& suffix);

Result estMomentsTask(Result& r, const EstModel& m, const EstSample& s);

Result estMleTask(Result& r, const EstModel& m, const EstSample& s);

Result estBiasTask(Result& r, const EstModel& m, const EstSample& s);

Result estFisherTask(Result& r, const EstModel& m, const EstSample& s);

Result estCrlbTask(Result& r, const EstModel& m, const EstSample& s);

Result estSufficiencyTask(Result& r, const EstModel& m, const EstSample& s);

Result estimationTopic(const TopicRequest& req);

//
// Proportion tests: the one- and two-sample z-tests, the exact binomial test,
// Fisher's exact test for a 2x2 table and McNemar's test for paired binary
// data.  The z statistics are exact rationals (their squares, which is what
// the p-value needs); the exact tests sum their own exact pmf or
// hypergeometric law, so their p-values are rationals and not normal-tail
// approximations.
enum class PropTest { One, Two, ExactBinomial, Fisher, McNemar };

bool propChoose(long long n, long long k, long long* out);

bool propParseTest(const std::string& text, PropTest* out);

bool propCount(const TopicRequest& req, const std::string& key,
               long long fallback, long long max, long long* out);

bool propAlpha(const TopicRequest& req, Rational* out);

double propNormalTail(double z, TestSide side);

/// The shared report: hypotheses, statistic, p-value and the decision at alpha.
/// The exact tests pass `pIsExact` and their rational; the z-tests pass the
/// normal-tail value and the exact statistic they started from.
struct PropOutcome {
    bool ok{false};
    std::string statisticName{"z"};
    Rational statisticSquared;
    double statistic{0.0};
    double pValue{0.0};
    Rational exactPValue;
    bool pIsExact{false};
    bool approximation{false};
    bool symmetricCheck{false};
};

Result propReport(Result& r, const PropOutcome& o, const Rational& alpha,
                  const std::string& hypotheses, const std::string& detail,
                  TestSide side);

Result propOneSample(const TopicRequest& req, TestSide side,
                     const Rational& alpha);

Result propTwoSample(const TopicRequest& req, TestSide side,
                     const Rational& alpha);

Result propExactBinomial(const TopicRequest& req, TestSide side,
                         const Rational& alpha);

Result propFisher(const TopicRequest& req, TestSide side,
                  const Rational& alpha);

Result propMcNemar(const TopicRequest& req, TestSide side,
                   const Rational& alpha);

Result proportionTestsTopic(const TopicRequest& req);

//
// Multiple linear regression on a small design: ordinary least squares through
// the Householder factorisation that already backs the two-variable
// workbench, coefficient t-tests, the overall F-test, adjusted R^2, variance
// inflation factors, polynomial regression and logistic regression by IRLS.
// Everything here is numeric by nature — a least-squares coefficient is a
// ratio of data, not a closed-form constant — so the answers are labelled
// numeric and every certificate recomputes the fit from the normal equations.
enum class RegTask { Fit, Tests, Vif, Poly, Logistic };

bool regParseTask(const std::string& text, RegTask* out);

bool regParseRows(const std::string& text,
                  std::vector<std::vector<double>>* out);

std::vector<std::vector<double>> regDesign(
    const std::vector<std::vector<double>>& predictors);

double regSse(const std::vector<std::vector<double>>& design,
              const std::vector<double>& y,
              const std::vector<double>& coefficients);

double regSyy(const std::vector<double>& y);

bool regWeighted(const std::vector<std::vector<double>>& design,
                 const std::vector<double>& y,
                 const std::vector<double>& weights,
                 std::vector<double>* coefficients);

void regAddModelStep(Result& r,
                     const std::vector<std::vector<double>>& predictors,
                     const std::vector<double>& y, const char* noteKey);

std::string regCoefficientLine(const std::vector<double>& coefficients);

Result regFitTask(Result& r, const std::vector<std::vector<double>>& predictors,
                  const std::vector<double>& y, const Rational& alpha);

Result regTestsTask(Result& r,
                    const std::vector<std::vector<double>>& predictors,
                    const std::vector<double>& y, const Rational& alpha);

Result regVifTask(Result& r, const std::vector<std::vector<double>>& predictors,
                  const std::vector<double>& y, const Rational& alpha);

Result regPolyTask(Result& r, const std::vector<std::vector<double>>& predictors,
                   const std::vector<double>& y, long long degree,
                   const Rational& alpha);

Result regLogisticTask(Result& r,
                       const std::vector<std::vector<double>>& predictors,
                       const std::vector<double>& y, const Rational& alpha);

Result regressionMultipleTopic(const TopicRequest& req);

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
