// infinit — discrete mathematics and probability workbenches: relations implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ------------------------------------------------- number theory and relations
Result isPrimeTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_isprime");
    long long n = 0;
    if (!intParam(req, "n", 97, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    const bool prime =
        infinit::discrete::isPrime(static_cast<unsigned long long>(n));
    const std::string plain =
        std::to_string(n) + (prime ? " is prime" : " is not prime");
    addStep(r, "step.title.discrete_isprime_method",
            Sym("deterministic Miller-Rabin, bases {2, 325, 9375, 28178, "
                "450775, 9780504, 1795265022}"),
            "step.note.discrete_isprime_method");
    unsigned long long witness = 0;
    const bool composite =
        infinit::discrete::millerRabinWitness(
            static_cast<unsigned long long>(n), &witness);
    if (composite) {
        addStep(r, "step.title.discrete_isprime_witness",
                Sym("no base in the set proves " + std::to_string(n) +
                    " prime; base " + std::to_string(witness) +
                    " witnesses compositeness"),
                "step.note.discrete_isprime_witness");
    }
    r.functions.push_back("method = deterministic Miller-Rabin");
    r.functions.push_back("range = 0 <= n <= 9223372036854775807");
    if (composite) {
        r.functions.push_back("witness_base = " + std::to_string(witness));
    }
    answerText(r, plain, "\\text{" + plain + "}");
    addCheck(r, "check.algorithm_completed", true);
    // For small composites the factorization itself certifies the verdict;
    // larger inputs rely on the deterministic base set.
    bool witnessOk = composite == !prime;
    if (n < 2) witnessOk = !prime;
    if (n >= 2 && composite && n <= 1000000000000LL) {
        std::map<long long, int> factors;
        witnessOk = witnessOk && infinit::discrete::factorize(n, &factors) &&
                    (factors.size() > 1 ||
                     (!factors.empty() && factors.begin()->second > 1));
    }
    addCheck(r, "check.discrete_isprime_witness", witnessOk, "", "",
             "a witness base proves compositeness");
    uint64_t root = 0, rem = 0;
    const bool sqrtDone = infinit::discrete::isqrtRem(
        static_cast<uint64_t>(n), &root, &rem);
    const bool sqrtIdentity =
        sqrtDone && rem <= static_cast<uint64_t>(n) &&
        root <= 0xFFFFFFFFULL &&
        root * root == static_cast<uint64_t>(n) - rem;
    const bool sqrtBounds = sqrtDone && rem <= 2 * root;
    addStep(r, "step.title.discrete_isqrt",
            Sym("isqrtrem(" + std::to_string(n) + ") = (" +
                std::to_string(root) + ", " + std::to_string(rem) +
                "), r^2 + rem = n"),
            "step.note.discrete_isqrt");
    addCheck(r, "check.discrete_isqrt_identity", sqrtIdentity, "", "",
             std::to_string(root) + "^2 + " + std::to_string(rem) + " = " +
                 std::to_string(n));
    addCheck(r, "check.discrete_isqrt_bounds", sqrtBounds, "", "",
             "0 <= " + std::to_string(rem) + " <= 2*" + std::to_string(root));
    const uint64_t np = infinit::discrete::nextPrime(
        static_cast<uint64_t>(n));
    const bool nextOk =
        np > static_cast<uint64_t>(n) && infinit::discrete::isPrime(np);
    addStep(r, "step.title.discrete_nextprime",
            Sym("nextprime(" + std::to_string(n) + ") = " +
                std::to_string(np)),
            "step.note.discrete_nextprime");
    addCheck(r, "check.discrete_nextprime", nextOk, "", "",
             std::to_string(np) + " is prime and greater than " +
                 std::to_string(n));
    return r;
}

Result factorizeTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_factorize");
    long long n = 0;
    if (!intParam(req, "n", 360, &n)) return codedFailure("bad_arguments");
    if (n < 2) return codedFailure("bad_arguments");
    std::map<long long, int> factors;
    if (!infinit::discrete::factorize(n, &factors) || factors.empty()) {
        return codedFailure("number_too_large");
    }
    std::ostringstream plain;
    std::ostringstream latex;
    plain << n << " = ";
    latex << n << " = ";
    bool first = true;
    long long product = 1;
    bool coherent = true;
    for (const auto& [prime, exponent] : factors) {
        if (!first) {
            plain << " * ";
            latex << " \\cdot ";
        }
        first = false;
        plain << prime;
        latex << prime;
        if (exponent > 1) {
            plain << "^" << exponent;
            latex << "^{" << exponent << "}";
        }
        for (int i = 0; i < exponent; ++i) {
            if (product > n / prime) {
                coherent = false;
                break;
            }
            product *= prime;
        }
    }
    coherent = coherent && product == n;
    addStep(r, "step.title.discrete_factorize_method",
            Sym("Miller-Rabin primality + Pollard-Brent factorization"),
            "step.note.discrete_factorize_method");
    r.functions.push_back("method = Miller-Rabin + Pollard-Brent");
    r.functions.push_back("range = 2 <= n <= 9223372036854775807");
    bool allPrime = true;
    long long distinct = 0, withMultiplicity = 0;
    for (const auto& [prime, exponent] : factors) {
        allPrime = allPrime &&
                   infinit::discrete::isPrime(
                       static_cast<unsigned long long>(prime));
        ++distinct;
        withMultiplicity += exponent;
    }
    r.functions.push_back("distinct_primes = " + std::to_string(distinct));
    r.functions.push_back("prime_factors_with_multiplicity = " +
                          std::to_string(withMultiplicity));
    r.functions.push_back("prime_input = " +
                          std::string(distinct == 1 && withMultiplicity == 1
                                          ? "yes"
                                          : "no"));
    // A Carmichael number is squarefree and p - 1 divides n - 1 for every
    // prime factor.  It defeats the Fermat test but not this one; the
    // factorization is only attempted for small inputs where it is cheap.
    bool carmichael = false;
    if (!(distinct == 1 && withMultiplicity == 1) && n <= 1000000000000LL) {
        bool squarefree = true;
        for (const auto& [prime, exponent] : factors) {
            (void)prime;
            if (exponent != 1) squarefree = false;
        }
        if (squarefree) {
            carmichael = true;
            for (const auto& [prime, exponent] : factors) {
                (void)exponent;
                if ((n - 1) % (prime - 1) != 0) carmichael = false;
            }
        }
        if (carmichael) {
            r.functions.push_back("carmichael = yes");
            r.functions.push_back(
                "note = every p - 1 divides n - 1, so the Fermat test fails; "
                "the deterministic base set still detects compositeness");
        }
    }
    answerText(r, plain.str(), latex.str());
    addCheck(r, "check.algorithm_completed", coherent);
    addCheck(r, "check.discrete_factorize_product", coherent, "", "",
             "product of the prime powers = n");
    addCheck(r, "check.discrete_factorize_prime_factors", allPrime, "", "",
             "every printed factor is prime");
    return r;
}

Result eulerPhiTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_phi");
    long long n = 0;
    if (!intParam(req, "n", 36, &n)) return codedFailure("bad_arguments");
    if (n < 1) return codedFailure("bad_arguments");
    long long phi = 0;
    if (!infinit::discrete::eulerPhi(n, &phi)) {
        return codedFailure("number_too_large");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("phi(n) = n * prod_p (1 - 1/p)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(phi),
                "\\varphi(" + std::to_string(n) + ") = " + std::to_string(phi));
    addCheck(r, "check.algorithm_completed", phi >= 1 && phi <= n);
    return r;
}

std::string relationMatrixText(const std::vector<std::vector<int>>& m) {
    std::string out = "[";
    for (std::size_t i = 0; i < m.size(); ++i) {
        if (i) out += ", ";
        out += "[";
        for (std::size_t j = 0; j < m[i].size(); ++j) {
            if (j) out += ", ";
            out += std::to_string(m[i][j]);
        }
        out += "]";
    }
    return out + "]";
}

std::string relationSetText(const std::vector<int>& values) {
    std::string out = "{";
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) out += ", ";
        out += std::to_string(values[i]);
    }
    return out + "}";
}

Result relationTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_relation");
    std::vector<std::vector<int>> matrix;
    if (!parse01Matrix(req.matrixText("matrix", "1,0;0,1"), &matrix)) {
        return codedFailure("bad_arguments");
    }
    infinit::discrete::RelationAnalysis analysis;
    if (!infinit::discrete::analyzeRelation(matrix, &analysis)) {
        return codedFailure("bad_arguments");
    }

    // A property that fails gets its first violating pair, so the reader can
    // see the row and column responsible instead of a bare "no".
    auto flag = [](bool value, const std::string& witness) {
        return std::string(value ? "yes" : "no") +
               (value ? "" : "; witness " + witness);
    };
    std::string reflexiveWitness = "none";
    std::string symmetricWitness = "none";
    std::string antisymmetricWitness = "none";
    std::string transitiveWitness = "none";
    for (std::size_t i = 0; i < matrix.size(); ++i) {
        if (reflexiveWitness == "none" && !matrix[i][i])
            reflexiveWitness = "(" + std::to_string(i) + "," +
                              std::to_string(i) + ")";
        for (std::size_t j = 0; j < matrix.size(); ++j) {
            if (symmetricWitness == "none" && matrix[i][j] &&
                !matrix[j][i])
                symmetricWitness = "(" + std::to_string(i) + "," +
                                   std::to_string(j) + ")";
            if (i < j && antisymmetricWitness == "none" && matrix[i][j] &&
                matrix[j][i])
                antisymmetricWitness = "(" + std::to_string(i) + "," +
                                       std::to_string(j) + ")";
            for (std::size_t k = 0; k < matrix.size(); ++k) {
                if (transitiveWitness == "none" && matrix[i][j] &&
                    matrix[j][k] && !matrix[i][k])
                    transitiveWitness = "(" + std::to_string(i) + "," +
                                        std::to_string(k) + ")";
            }
        }
    }

    std::string plain;
    if (analysis.equivalence) {
        plain = "equivalence relation";
    } else if (analysis.partialOrder) {
        plain = analysis.totalOrder ? "total order" : "partial order";
    } else {
        plain = "not an equivalence relation or a partial order";
    }
    plain += " (reflexive=" + flag(analysis.reflexive, reflexiveWitness) +
             ", symmetric=" + flag(analysis.symmetric, symmetricWitness) +
             ", transitive=" + flag(analysis.transitive, transitiveWitness) +
             ")";
    if (analysis.partialOrder && !analysis.hasseEdges.empty()) {
        plain += "; Hasse cover: ";
        for (std::size_t i = 0; i < analysis.hasseEdges.size(); ++i) {
            if (i) plain += ", ";
            plain += std::to_string(analysis.hasseEdges[i].first) + "-" +
                     std::to_string(analysis.hasseEdges[i].second);
        }
    }
    std::string latex = "\\text{" + plain + "}";

    addStep(r, "step.title.discrete_relation_matrix",
            Sym("R = " + relationMatrixText(matrix)),
            "step.note.discrete_relation_matrix");
    addStep(r, "step.title.discrete_relation_closure",
            Sym("R+ = " + relationMatrixText(analysis.transitiveClosure)),
            "step.note.discrete_relation_closure");
    addStep(r, "step.title.discrete_relation_properties",
            Sym("reflexive=" + flag(analysis.reflexive, reflexiveWitness) +
                ", symmetric=" + flag(analysis.symmetric, symmetricWitness) +
                ", antisymmetric=" +
                flag(analysis.antisymmetric, antisymmetricWitness) +
                ", transitive=" + flag(analysis.transitive, transitiveWitness)),
            "step.note.discrete_relation_properties");

    r.functions.push_back("reflexive = " +
                          flag(analysis.reflexive, reflexiveWitness));
    r.functions.push_back("irreflexive = " +
                          std::string(analysis.irreflexive ? "yes" : "no"));
    r.functions.push_back("symmetric = " +
                          flag(analysis.symmetric, symmetricWitness));
    r.functions.push_back("antisymmetric = " +
                          flag(analysis.antisymmetric, antisymmetricWitness));
    r.functions.push_back("transitive = " +
                          flag(analysis.transitive, transitiveWitness));
    r.functions.push_back("transitive_closure = " +
                          relationMatrixText(analysis.transitiveClosure));

    if (analysis.equivalence) {
        std::string classes;
        for (std::size_t i = 0; i < analysis.equivalenceClasses.size(); ++i) {
            if (i) classes += ", ";
            classes += relationSetText(analysis.equivalenceClasses[i]);
        }
        r.functions.push_back("equivalence_classes = " + classes);
    }
    if (analysis.partialOrder) {
        r.functions.push_back("minimal = " +
                              relationSetText(analysis.minimal));
        r.functions.push_back("maximal = " +
                              relationSetText(analysis.maximal));
        r.functions.push_back("least = " +
                              relationSetText(analysis.least));
        r.functions.push_back("greatest = " +
                              relationSetText(analysis.greatest));
        r.functions.push_back("lattice = " +
                              std::string(analysis.lattice ? "yes" : "no"));
        addStep(r, "step.title.discrete_relation_order",
                Sym("minimal = " + relationSetText(analysis.minimal) +
                    ", maximal = " + relationSetText(analysis.maximal) +
                    ", least = " + relationSetText(analysis.least) +
                    ", greatest = " + relationSetText(analysis.greatest) +
                    ", lattice = " +
                    std::string(analysis.lattice ? "yes" : "no")),
                "step.note.discrete_relation_order");
    }

    // Certify the closure and the property flags directly from the matrix.
    bool closureContainsInput = true;
    bool closureTransitive = true;
    for (std::size_t i = 0; i < matrix.size(); ++i) {
        for (std::size_t j = 0; j < matrix.size(); ++j) {
            if (matrix[i][j] && !analysis.transitiveClosure[i][j])
                closureContainsInput = false;
            if (!analysis.transitiveClosure[i][j]) continue;
            for (std::size_t k = 0; k < matrix.size(); ++k)
                if (analysis.transitiveClosure[j][k] &&
                    !analysis.transitiveClosure[i][k])
                    closureTransitive = false;
        }
    }
    bool flagsMatch = analysis.reflexive == (reflexiveWitness == "none") &&
                      analysis.symmetric == (symmetricWitness == "none") &&
                      analysis.antisymmetric == (antisymmetricWitness == "none") &&
                      analysis.transitive == (transitiveWitness == "none");

    answerText(r, plain, latex);
    addCheck(r, "check.discrete_relation_closure_contains_input",
             closureContainsInput, "", "", "R \\subseteq R^{+}");
    addCheck(r, "check.discrete_relation_closure_transitive",
             closureTransitive, "", "",
             "R^{+} \\circ R^{+} \\subseteq R^{+}");
    addCheck(r, "check.discrete_relation_flags_match", flagsMatch);
    return r;
}

Result chiSquareIndependenceTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chisq_indep");
    std::vector<std::vector<double>> table;
    if (!parseTable(req.listText("table", "10,20;30,40"), &table)) {
        return codedFailure("bad_arguments");
    }
    infinit::probability::TestResult test;
    if (!infinit::probability::chiSquareIndependence(table, &test)) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("chi^2 = sum (O - E)^2 / E"),
            "step.note.no_elementary_closed_form");
    addStep(r, "step.title.chisq_expected_table",
            Sym("E_ij = row_i col_j / total"),
            "step.note.chisq_expected_table");
    answerNumeric(r, test.pValue,
                  "p \\approx " + formatNumber(test.pValue, 10, 0.0));
    r.functions.push_back("\\chi^2 = " + formatNumber(test.statistic, 8, 0.0));
    r.functions.push_back("df = " +
                          formatNumber(test.degreesOfFreedom, 0, 0.0));

    std::vector<double> rowTotals(table.size(), 0.0);
    std::vector<double> columnTotals(table[0].size(), 0.0);
    double total = 0.0;
    for (std::size_t i = 0; i < table.size(); ++i) {
        for (std::size_t j = 0; j < table[i].size(); ++j) {
            rowTotals[i] += table[i][j];
            columnTotals[j] += table[i][j];
            total += table[i][j];
        }
    }
    double contributionSum = 0.0;
    bool lowExpected = false;
    std::string expectedLine = "expected:";
    std::string contributionLine = "contributions:";
    for (std::size_t i = 0; i < table.size(); ++i) {
        if (i > 0) {
            expectedLine += ";";
            contributionLine += ";";
        }
        for (std::size_t j = 0; j < table[i].size(); ++j) {
            const double expected = rowTotals[i] * columnTotals[j] / total;
            if (expected < 5.0) lowExpected = true;
            const double contribution =
                (table[i][j] - expected) * (table[i][j] - expected) / expected;
            contributionSum += contribution;
            expectedLine += " " + formatNumber(expected, 8, 0.0);
            contributionLine += " " + formatNumber(contribution, 8, 0.0);
        }
    }
    r.functions.push_back(expectedLine);
    r.functions.push_back(contributionLine);
    if (lowExpected)
        r.warnings.push_back("warning.prob_low_expected_count");
    addCheck(r, "check.probability_is_valid",
             test.pValue >= 0.0 && test.pValue <= 1.0);
    addCheck(r, "check.chisq_contributions_sum",
             std::fabs(contributionSum - test.statistic) <=
                 1e-9 * std::max(1.0, std::fabs(test.statistic)));
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
