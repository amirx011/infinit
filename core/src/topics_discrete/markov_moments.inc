// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ------------------------------------------------------- Markov and moments

Result markovTopic(const TopicRequest& req) {
    Result r = baseResult("prob_markov");
    const std::string raw = req.matrixText("matrix", "1/2,1/2;1/3,2/3");
    std::vector<std::vector<Rational>> transition;
    for (const auto& row : splitOn(raw, ';', '\n')) {
        std::vector<Rational> values;
        if (!parseRationalList(row, &values)) return codedFailure("bad_arguments");
        transition.push_back(values);
    }
    if (transition.empty()) return codedFailure("bad_arguments");
    for (const auto& row : transition) {
        if (row.size() != transition.size()) return codedFailure("bad_arguments");
    }
    MarkovChainResult chain;
    if (!infinit::probability::analyzeMarkovChain(transition, &chain)) {
        return codedFailure("bad_arguments");
    }
    if (!chain.stochastic) return codedFailure("bad_arguments");
    if (chain.stationary.empty()) return codedFailure("no_closed_form");
    std::ostringstream plain;
    std::ostringstream latex;
    for (std::size_t c = 0; c < chain.stationary.size(); ++c) {
        if (c) {
            plain << " | ";
            latex << ",\\quad ";
        }
        plain << "pi = (" << joinRationals(chain.stationary[c]) << ")";
        latex << "\\pi = \\left(";
        for (std::size_t i = 0; i < chain.stationary[c].size(); ++i) {
            if (i) latex << ",\\ ";
            latex << toLatex(Num(chain.stationary[c][i]));
        }
        latex << "\\right)";
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("pi P = pi,  sum_i pi_i = 1"),
            "step.note.exact_rational_arithmetic");
    answerText(r, plain.str(), latex.str());
    bool normalised = true;
    for (const auto& row : chain.stationary) {
        Rational sum(0);
        for (const auto& p : row) sum = sum + p;
        if (!(sum == Rational(1))) normalised = false;
    }
    addCheck(r, "check.matrix_is_stochastic", chain.stochastic);
    addCheck(r, "check.probability_is_valid", normalised);
    return r;
}

Result mgfTopic(const TopicRequest& req) {
    Result r = baseResult("prob_mgf");
    long long n = 0;
    if (!intParam(req, "n", 2, &n)) return codedFailure("bad_arguments");
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || n > 64) return codedFailure("bad_arguments");
    const Ex mgf = infinit::probability::binomialMgf(static_cast<int>(n), p);
    if (!mgf) return codedFailure("no_closed_form");
    addStep(r, "step.title.apply_the_formula",
            Sym("M_X(t) = (q + p e^t)^n"),
            "step.note.standard_definition");
    r.solution = mgf;
    r.solutionLatex = toLatex(mgf);
    // Every moment generating function takes the value 1 at t = 0.
    bool evaluated = false;
    const double atZero = evalReal(mgf, {{"t", 0.0}}, &evaluated);
    addCheck(r, "check.definition_applies",
             evaluated && std::isfinite(atZero) && std::fabs(atZero - 1.0) <= 1e-12,
             "", "", "M_X(0) = 1");
    return r;
}

