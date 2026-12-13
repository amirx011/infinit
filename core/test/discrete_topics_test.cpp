// Curriculum workbenches for discrete mathematics and probability: each topic
// is exercised through the same TopicRequest path the Flutter app uses, and
// the exact answers are checked against independent reference values.
#include "topics.hpp"

#include <cmath>
#include <iostream>
#include <string>

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static void expectNear(double actual, double expected, double tolerance,
                       const std::string& what) {
    const double scale = std::max(1.0, std::fabs(expected));
    expect(std::isfinite(actual) &&
               std::fabs(actual - expected) <= tolerance * scale,
           what + " (got " + std::to_string(actual) + ", want " +
               std::to_string(expected) + ")");
}

static ode::Result run(const std::string& topic,
                       std::map<std::string, double> nums = {},
                       std::map<std::string, std::string> strs = {}) {
    ode::TopicRequest req;
    req.topic = topic;
    req.nums = std::move(nums);
    req.strs = std::move(strs);
    return ode::solveTopic(req);
}

static std::string plain(const ode::Result& r) {
    return r.solution ? ode::toPlain(r.solution) : std::string();
}

int main() {
    // ------------------------------------------------------------ combinatorics
    ode::Result r = run("discrete_combinations", {{"n", 10}, {"k", 3}});
    expect(r.ok && plain(r) == "120", "C(10,3) = 120");
    expect(r.closedForm, "binomial coefficient is closed form");
    expect(!r.steps.empty() && !r.checks.empty(), "binomial coefficient has work");

    r = run("discrete_permutations", {{"n", 10}, {"r", 3}});
    expect(r.ok && plain(r) == "720", "P(10,3) = 720");

    r = run("discrete_derangements", {{"n", 5}});
    expect(r.ok && plain(r) == "44", "!5 = 44");

    r = run("discrete_stirling", {{"n", 6}, {"k", 3}},
            {{"kind", "second"}});
    expect(r.ok && plain(r) == "90", "S(6,3) = 90");
    r = run("discrete_stirling", {{"n", 6}, {"k", 3}}, {{"kind", "first"}});
    expect(r.ok && plain(r) == "-225", "s(6,3) = -225 (signed)");

    r = run("discrete_bell", {{"n", 8}});
    expect(r.ok && plain(r) == "4140", "B(8) = 4140");

    r = run("discrete_catalan", {{"n", 8}});
    expect(r.ok && plain(r) == "1430", "C(8) = 1430");

    r = run("discrete_partitions", {{"n", 20}});
    expect(r.ok && plain(r) == "627", "p(20) = 627");

    r = run("discrete_recurrence", {{"index", 10}},
            {{"coeffs", "1,1"}, {"initials", "0,1"}});
    expect(r.ok && plain(r) == "55", "Fibonacci F(10) = 55");
    expect(r.closedForm && r.solutionLatex.find("sqrt") != std::string::npos,
           "the recurrence also reports the Binet closed form");

    // ------------------------------------------------------------ number theory
    r = run("discrete_crt", {}, {{"moduli", "3,5,7"}, {"residues", "2,3,2"}});
    expect(r.ok, "CRT runs");
    expect(plain(r).find("23") != std::string::npos &&
               plain(r).find("105") != std::string::npos,
           "CRT gives x = 23 mod 105");

    r = run("discrete_modinv", {{"a", 3}, {"m", 11}});
    expect(r.ok && plain(r) == "4", "3^-1 mod 11 = 4");

    // The self-check multiplies a by its inverse; a negative a and a modulus
    // above 2^53 must survive that step.
    r = run("discrete_modinv", {{"a", -3}, {"m", 11}});
    expect(r.ok && plain(r) == "7", "-3^-1 mod 11 = 7");
    expect(!r.checks.empty() && r.checks.back().ok,
           "the modular check accepts a negative residue");
    r = run("discrete_modinv", {},
            {{"a", "12345678901234567"}, {"m", "1000000000000000003"}});
    expect(r.ok && plain(r) == "95364678639142714",
           "a 64-bit modular inverse stays exact");
    expect(!r.checks.empty() && r.checks.back().ok,
           "the 64-bit inverse passes its self-check");

    // ------------------------------------------------------------------- logic
    r = run("discrete_boolean", {}, {{"formula", "p | !p"}});
    expect(r.ok, "truth table runs");
    expect(plain(r).find("tautology") != std::string::npos,
           "p | !p is a tautology");
    expect(!r.steps.empty(), "the truth table is shown");
    expect(!r.functions.empty() && r.functions[0].find("| 1") != std::string::npos &&
               r.functions[0].find('\n') != std::string::npos,
           "the truth table rows are included, not only the header");

    // ------------------------------------------------------------------ graphs
    r = run("discrete_graph_paths", {{"n", 4}, {"source", 0}, {"sink", 3}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "shortest"}});
    expect(r.ok && plain(r).find("3") != std::string::npos,
           "shortest path 0 -> 3 is 3");
    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "mst"}});
    expect(r.ok && plain(r).find("3") != std::string::npos, "MST weight is 3");

    r = run("discrete_graph_structure", {{"n", 4}},
            {{"edges", "0-1,1-2,2-3,3-0"}, {"task", "eulerian"}});
    expect(r.ok && plain(r).find("Eulerian circuit") != std::string::npos,
           "a square has an Eulerian circuit");
    r = run("discrete_graph_structure", {{"n", 4}},
            {{"edges", "0-1,1-2,2-3,3-0"}, {"task", "trees"}});
    expect(r.ok && plain(r).find("4") != std::string::npos,
           "a square has four spanning trees");

    // ------------------------------------------------------------ conditioning
    r = run("prob_bayes");
    expect(r.ok, "Bayes runs");
    expect(plain(r).find("P(H1|E)") != std::string::npos,
           "Bayes reports the posterior");
    expect(r.closedForm, "Bayes is exact");

    r = run("prob_total");
    expect(r.ok && plain(r) == "4/15", "P(E) = 4/15");

    // ------------------------------------------------- discrete distributions
    r = run("prob_binomial");
    expect(r.ok && plain(r) == "63/256", "Binomial(10,1/2) pmf at 5");
    r = run("prob_binomial", {{"n", 10}, {"k", 5}}, {{"kind", "cdf"}});
    expect(r.ok && plain(r) == "319/512", "Binomial(10,1/2) cdf at 5");
    // A JSON number for p must be read, not replaced by the default 1/2.
    r = run("prob_binomial", {{"n", 10}, {"k", 3}, {"p", 0.4}});
    expect(r.ok && plain(r) == "419904/1953125",
           "a numeric p parameter is honoured");

    r = run("prob_geometric", {{"k", 5}});
    expect(r.ok && plain(r) == "16/243", "Geometric(1/3) pmf at 5");
    r = run("prob_geometric", {{"k", 5}}, {{"p", "2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a geometric probability above one is refused");
    // The old parser multiplied by 1e9 and rounded: 1e-10 became zero.
    r = run("prob_geometric", {{"k", 1}}, {{"p", "0.0000000001"}});
    expect(r.ok && plain(r) == "1/10000000000",
           "a probability below 1e-9 stays exact");

    r = run("prob_negbinom", {{"failures", 4}, {"successes", 2}});
    expect(r.ok && plain(r) == "5/64", "Negative binomial pmf");

    r = run("prob_hypergeometric");
    expect(r.ok, "Hypergeometric pmf runs");
    expect(r.closedForm, "Hypergeometric pmf is exact");

    // Exact rationals are int64: once the PMF no longer fits, the workbench
    // must answer numerically instead of failing.
    r = run("prob_geometric", {{"k", 40}});
    expect(r.ok && !r.closedForm && r.hasNumeric, "geometric k=40 falls back to numeric");
    expectNear(r.numericValue, 4.521886341908304e-08, 1e-10,
               "geometric(1/3) pmf at 40");

    r = run("prob_binomial", {{"n", 200}, {"k", 100}}, {{"kind", "cdf"}});
    expect(r.ok && !r.closedForm && r.hasNumeric, "binomial cdf n=200 is numeric");
    expectNear(r.numericValue, 0.5281742395046048, 1e-9, "binomial cdf n=200 k=100");

    r = run("prob_negbinom", {{"failures", 100}, {"successes", 2}});
    expect(r.ok && !r.closedForm, "negative binomial failure count stays numeric");
    expectNear(r.numericValue, 2.7602788564951636e-17, 1e-9,
               "negative binomial(100 failures, 2 successes)");

    // Evaluating the PMF in log space keeps a large case finite: the binomial
    // coefficient C(1499, 750) is about 1e449, which overflows a double while
    // the probability itself is an ordinary 0.0103.
    r = run("prob_negbinom", {{"failures", 750}, {"successes", 750}},
            {{"p", "1/2"}});
    expect(r.ok && !r.closedForm && r.hasNumeric,
           "a large negative-binomial PMF stays numeric");
    expectNear(r.numericValue, 0.010298928756, 1e-9,
               "negative binomial(750 failures, 750 successes)");

    r = run("prob_hypergeometric", {{"population", 1000}, {"successes", 500},
                                    {"draws", 100}, {"k", 50}});
    expect(r.ok, "hypergeometric with a large population runs");
    expectNear(r.numericValue, 0.0838920920928312, 1e-9,
               "hypergeometric(1000,500,100,50)");

    r = run("prob_poisson");
    expect(r.ok && !r.closedForm, "Poisson pmf is numeric");
    expectNear(r.numericValue, 0.2137630172, 1e-8, "Poisson(2.5) pmf at 3");

    // Counts are narrowed to int and feed exact coefficients; an out-of-range
    // request is refused instead of being truncated into a different problem.
    r = run("prob_poisson", {{"k", 5e18}, {"lambda", 2.5}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unrepresentable Poisson count is refused");
    r = run("prob_hypergeometric", {{"population", 5e9}, {"successes", 10},
                                    {"draws", 5}, {"k", 2}});
    expect(!r.ok && r.errorCode == "number_too_large",
           "an unrepresentable hypergeometric population is refused");
    r = run("prob_negbinom", {{"failures", 4}, {"successes", 5e9}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unrepresentable success count is refused");

    // ----------------------------------------------- continuous distributions
    r = run("prob_normal");
    expect(r.ok && !r.closedForm, "Normal cdf is numeric");
    expectNear(r.numericValue, 0.8413447461, 1e-9, "Phi(1)");

    r = run("prob_normal", {{"x", 0.975}}, {{"kind", "quantile"}});
    expectNear(r.numericValue, 1.9599639845, 1e-6, "Phi^-1(0.975)");

    r = run("prob_gamma", {{"x", 2}, {"shape", 3}, {"rate", 2}});
    expectNear(r.numericValue, 0.7618966944, 1e-8, "Gamma(3,2) cdf at 2");

    r = run("prob_beta", {{"x", 0.4}, {"a", 2}, {"b", 3}});
    expectNear(r.numericValue, 0.5248, 1e-9, "Beta(2,3) cdf at 0.4");

    r = run("prob_chi2", {{"x", 3.5}, {"df", 4}});
    expectNear(r.numericValue, 0.5221216555, 1e-8, "chi2(4) cdf at 3.5");

    r = run("prob_t", {{"x", 1.5}, {"df", 10}});
    expectNear(r.numericValue, 0.9177463368, 1e-6, "t(10) cdf at 1.5");

    r = run("prob_f", {{"x", 2}, {"df1", 5}, {"df2", 10}});
    expectNear(r.numericValue, 0.8358050491, 1e-8, "F(5,10) cdf at 2");

    // -------------------------------------------------------------- statistics
    r = run("prob_describe");
    expect(r.ok, "describe runs");
    expect(plain(r).find("mean = 5") != std::string::npos, "mean is 5");
    expect(plain(r).find("median = 4.5") != std::string::npos, "median is 4.5");

    // A column pasted from a spreadsheet arrives with tabs and newlines, not
    // commas.  The same hand-typed list must parse.
    r = run("prob_describe", {}, {{"data", "2 4\t4\n4 5 5 7 9"}});
    expect(r.ok, "a whitespace-separated sample parses");
    expect(plain(r).find("mean = 5") != std::string::npos,
           "the pasted column has mean 5");
    expect(plain(r).find("n = 8") != std::string::npos,
           "the pasted column has eight observations");

    r = run("prob_regression");
    expect(r.ok, "regression runs");
    expect(plain(r).find("0.6") != std::string::npos, "slope is 0.6");

    r = run("prob_regression", {}, {{"x", "2,2,2,2"}, {"y", "1,2,3,4"}});
    expect(!r.ok && r.errorCode == "prob.collinear_design_matrix",
           "a constant predictor reports the collinear-design code");

    r = run("prob_correlation");
    expect(r.ok && r.numericValue > 0.77 && r.numericValue < 0.78,
           "Pearson r is about 0.775");

    r = run("prob_ztest");
    expect(r.ok && r.numericValue >= 0.0 && r.numericValue <= 1.0,
           "z-test p-value is a probability");

    r = run("prob_ttest");
    expect(r.ok, "one-sample t-test runs");
    expectNear(r.numericValue, 0.013237, 1e-5, "one-sample t-test p-value");

    r = run("prob_ttest2");
    expect(r.ok && r.numericValue >= 0.0 && r.numericValue <= 1.0,
           "two-sample t-test p-value");

    r = run("prob_chisq_gof");
    expect(r.ok, "chi-square goodness of fit runs");
    expectNear(r.numericValue, 1.7e-4, 1e-5, "goodness-of-fit p-value");

    r = run("prob_anova");
    expect(r.ok && r.numericValue < 0.01, "ANOVA detects the group shift");

    r = run("prob_ci");
    expect(r.ok, "confidence interval runs");
    expect(plain(r).find("1.036") != std::string::npos, "lower bound ~1.037");

    r = run("prob_markov");
    expect(r.ok, "Markov chain runs");
    expect(plain(r).find("2/5") != std::string::npos &&
               plain(r).find("3/5") != std::string::npos,
           "stationary distribution is (2/5, 3/5)");
    expect(r.closedForm, "stationary distribution is exact");

    r = run("prob_mgf", {{"n", 2}});
    expect(r.ok && r.closedForm, "binomial MGF is exact");
    expect(r.solutionLatex.find("t") != std::string::npos,
           "the MGF is a function of t");

    // ---------------------------------------------------------- invalid inputs
    r = run("discrete_combinations", {{"n", 3}, {"k", 5}});
    expect(!r.ok && r.errorCode == "bad_arguments", "k > n is refused");

    r = run("prob_binomial", {{"n", 10}, {"k", 11}});
    expect(!r.ok && r.errorCode == "bad_arguments", "k > n is refused (pmf)");

    r = run("prob_normal", {{"x", 1}, {"sigma", 0}});
    expect(!r.ok && r.errorCode == "bad_arguments", "sigma = 0 is refused");

    if (failures == 0) {
        std::cout << "discrete_topics_test: all checks passed\n";
        return 0;
    }
    std::cout << failures << " failure(s)\n";
    return 1;
}
