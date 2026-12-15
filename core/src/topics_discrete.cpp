// Infinit Lab — discrete mathematics, logic, graph and probability
// workbenches.
//
// Every topic here answers from the exact engines in infinit/discrete.hpp and
// infinit/probability.hpp.  Rational answers stay rational.  A distribution
// CDF, quantile, p-value or confidence interval that has no elementary closed
// form is reported as a numeric value and marked `closedForm = false`, never
// dressed up as exact.
// SPDX-License-Identifier: Apache-2.0
#include "topics_discrete.hpp"

#include "topic_common.hpp"
#include "numeric.hpp"
#include "special_functions.hpp"
#include "calculus_ext.hpp"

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
namespace {

#include "topics_discrete/parsing.inc"
#include "topics_discrete/divide_conquer.inc"
#include "topics_discrete/enumerative.inc"
#include "topics_discrete/generating_functions.inc"
#include "topics_discrete/groups.inc"
#include "topics_discrete/number_theory.inc"
#include "topics_discrete/logic.inc"
#include "topics_discrete/graphs.inc"
#include "topics_discrete/conditioning.inc"
#include "topics_discrete/discrete_distributions.inc"
#include "topics_discrete/continuous_distributions.inc"
#include "topics_discrete/statistics.inc"
#include "topics_discrete/markov_moments.inc"
#include "topics_discrete/relations.inc"
#include "topics_discrete/joint.inc"
#include "topics_discrete/expectation.inc"
#include "topics_discrete/more_distributions.inc"
#include "topics_discrete/estimation.inc"
#include "topics_discrete/proportion_tests.inc"
#include "topics_discrete/regression_multiple.inc"
} // namespace

bool isDiscreteTopic(const std::string& topic) {
    static const std::vector<std::string> ids = {
        "discrete_combinations", "discrete_permutations", "discrete_derangements",
        "discrete_stirling",     "discrete_bell",         "discrete_catalan",
        "discrete_partitions",   "discrete_recurrence",   "discrete_crt",
        "discrete_modinv",       "discrete_boolean",      "discrete_graph_paths",
        "discrete_graph_structure", "discrete_isprime",   "discrete_factorize",
        "discrete_phi",          "discrete_relation",   "discrete_gcd",
        "discrete_genfunc",      "discrete_group"};
    return std::find(ids.begin(), ids.end(), topic) != ids.end();
}

bool isProbabilityTopic(const std::string& topic) {
    static const std::vector<std::string> ids = {
        "prob_bayes",       "prob_total",      "prob_binomial",
        "prob_geometric",   "prob_negbinom",   "prob_hypergeometric",
        "prob_poisson",     "prob_normal",     "prob_gamma",
        "prob_beta",        "prob_chi2",       "prob_t",
        "prob_f",           "prob_describe",   "prob_correlation",
        "prob_regression",  "prob_ztest",      "prob_ttest",
        "prob_ttest2",      "prob_chisq_gof",  "prob_anova",
        "prob_ci",          "prob_markov",     "prob_mgf",
        "prob_chisq_indep", "prob_joint", "prob_expectation",
        "prob_more_distributions", "prob_estimation",
        "prob_tests_proportion", "prob_regression_multiple"};
    return std::find(ids.begin(), ids.end(), topic) != ids.end();
}

Result solveDiscreteTopic(const TopicRequest& req) {
    const std::string& t = req.topic;
    if (t == "discrete_combinations") return combinationsTopic(req);
    if (t == "discrete_permutations") return permutationsTopic(req);
    if (t == "discrete_derangements") return derangementsTopic(req);
    if (t == "discrete_stirling") return stirlingTopic(req);
    if (t == "discrete_bell") return bellTopic(req);
    if (t == "discrete_catalan") return catalanTopic(req);
    if (t == "discrete_partitions") return partitionsTopic(req);
    if (t == "discrete_recurrence") return recurrenceTopic(req);
    if (t == "discrete_crt") return crtTopic(req);
    if (t == "discrete_modinv") return modInverseTopic(req);
    if (t == "discrete_boolean") return booleanTopic(req);
    if (t == "discrete_graph_paths") return graphPathsTopic(req);
    if (t == "discrete_graph_structure") return graphStructureTopic(req);
    if (t == "discrete_isprime") return isPrimeTopic(req);
    if (t == "discrete_factorize") return factorizeTopic(req);
    if (t == "discrete_phi") return eulerPhiTopic(req);
    if (t == "discrete_relation") return relationTopic(req);
    if (t == "discrete_gcd") return gcdTopic(req);
    if (t == "discrete_genfunc") return genfuncTopic(req);
    if (t == "discrete_group") return groupTopic(req);
    return codedFailure("unknown_topic");
}

Result solveProbabilityTopic(const TopicRequest& req) {
    const std::string& t = req.topic;
    if (t == "prob_bayes") return bayesTopic(req);
    if (t == "prob_total") return totalProbabilityTopic(req);
    if (t == "prob_binomial") return binomialTopic(req);
    if (t == "prob_geometric") return geometricTopic(req);
    if (t == "prob_negbinom") return negativeBinomialTopic(req);
    if (t == "prob_hypergeometric") return hypergeometricTopic(req);
    if (t == "prob_poisson") return poissonTopic(req);
    if (t == "prob_normal") return normalTopic(req);
    if (t == "prob_gamma") return gammaTopic(req);
    if (t == "prob_beta") return betaTopic(req);
    if (t == "prob_chi2") return chiSquareTopic(req);
    if (t == "prob_t") return studentTTopic(req);
    if (t == "prob_f") return fTopic(req);
    if (t == "prob_describe") return describeTopic(req);
    if (t == "prob_correlation") return correlationTopic(req);
    if (t == "prob_regression") return regressionTopic(req);
    if (t == "prob_ztest") return zTestTopic(req);
    if (t == "prob_ttest") return tTestOneTopic(req);
    if (t == "prob_ttest2") return tTestTwoTopic(req);
    if (t == "prob_chisq_gof") return chiSquareGofTopic(req);
    if (t == "prob_anova") return anovaTopic(req);
    if (t == "prob_ci") return confidenceIntervalTopic(req);
    if (t == "prob_markov") return markovTopic(req);
    if (t == "prob_mgf") return mgfTopic(req);
    if (t == "prob_chisq_indep") return chiSquareIndependenceTopic(req);
    if (t == "prob_joint") return jointTopic(req);
    if (t == "prob_expectation") return expectationTopic(req);
    if (t == "prob_more_distributions") return moreDistributionsTopic(req);
    if (t == "prob_estimation") return estimationTopic(req);
    if (t == "prob_tests_proportion") return proportionTestsTopic(req);
    if (t == "prob_regression_multiple") return regressionMultipleTopic(req);
    return codedFailure("unknown_topic");
}

} // namespace ode
