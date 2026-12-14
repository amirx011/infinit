// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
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
    addStep(r, "step.title.run_the_algorithm", Sym("Miller-Rabin"),
            "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain, "\\text{" + plain + "}");
    addCheck(r, "check.algorithm_completed", true);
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
    addStep(r, "step.title.run_the_algorithm",
            Sym("trial division and Pollard-Brent"),
            "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain.str(), latex.str());
    addCheck(r, "check.algorithm_completed", coherent);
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

static std::string relationMatrixText(const std::vector<std::vector<int>>& m) {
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

static std::string relationSetText(const std::vector<int>& values) {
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

