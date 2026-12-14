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
    std::string plain;
    if (analysis.equivalence) {
        plain = "equivalence relation";
    } else if (analysis.partialOrder) {
        plain = analysis.totalOrder ? "total order" : "partial order";
    } else {
        plain = "not an equivalence relation or a partial order";
    }
    plain += " (reflexive=" + std::string(analysis.reflexive ? "yes" : "no") +
             ", symmetric=" + std::string(analysis.symmetric ? "yes" : "no") +
             ", transitive=" + std::string(analysis.transitive ? "yes" : "no") +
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
    addStep(r, "step.title.run_the_algorithm", Sym("Warshall closure"),
            "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain, latex);
    addCheck(r, "check.algorithm_completed", true);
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
    answerNumeric(r, test.pValue,
                  "p \\approx " + formatNumber(test.pValue, 10, 0.0));
    r.functions.push_back("\\chi^2 = " + formatNumber(test.statistic, 8, 0.0));
    r.functions.push_back("df = " +
                          formatNumber(test.degreesOfFreedom, 0, 0.0));
    addCheck(r, "check.probability_is_valid",
             test.pValue >= 0.0 && test.pValue <= 1.0);
    return r;
}

