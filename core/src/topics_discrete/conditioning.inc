// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ------------------------------------------------------------- conditioning

Result bayesTopic(const TopicRequest& req) {
    Result r = baseResult("prob_bayes");
    std::vector<Rational> priors, likelihoods;
    if (!parseRationalList(req.listText("priors", "1/2,1/3,1/6"), &priors) ||
        !parseRationalList(req.listText("likelihoods", "1/5,1/4,1/2"),
                           &likelihoods)) {
        return codedFailure("bad_arguments");
    }
    if (priors.size() != likelihoods.size() || priors.empty()) {
        return codedFailure("bad_arguments");
    }
    std::vector<Rational> posterior;
    if (!infinit::probability::bayesPosterior(priors, likelihoods, &posterior)) {
        return codedFailure("bad_arguments");
    }
    std::ostringstream plain;
    std::ostringstream latex;
    for (std::size_t i = 0; i < posterior.size(); ++i) {
        if (i) {
            plain << ", ";
            latex << ",\\quad ";
        }
        plain << "P(H" << (i + 1) << "|E) = " << toPlain(Num(posterior[i]));
        latex << "P(H_{" << (i + 1) << "}\\mid E) = " << toLatex(Num(posterior[i]));
    }
    addStep(r, "step.title.list_the_events",
            Sym("priors: " + joinRationals(priors)),
            "step.note.standard_definition");
    addStep(r, "step.title.compute_the_posterior",
            Sym("P(H_i|E) = P(E|H_i) P(H_i) / sum_j P(E|H_j) P(H_j)"),
            "step.note.exact_rational_arithmetic");
    answerText(r, plain.str(), latex.str());
    Rational total(0);
    for (const auto& p : posterior) total = total + p;
    addCheck(r, "check.probability_is_valid", total == Rational(1));
    return r;
}

Result totalProbabilityTopic(const TopicRequest& req) {
    Result r = baseResult("prob_total");
    std::vector<Rational> priors, likelihoods;
    if (!parseRationalList(req.listText("priors", "1/2,1/3,1/6"), &priors) ||
        !parseRationalList(req.listText("likelihoods", "1/5,1/4,1/2"),
                           &likelihoods)) {
        return codedFailure("bad_arguments");
    }
    if (priors.size() != likelihoods.size() || priors.empty()) {
        return codedFailure("bad_arguments");
    }
    Rational value;
    if (!infinit::probability::totalProbability(priors, likelihoods, &value)) {
        return codedFailure("bad_arguments");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("P(E) = sum_i P(E|H_i) P(H_i)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, value, "P(E) = " + toLatex(Num(value)));
    addCheck(r, "check.probability_is_valid",
             !(value < Rational(0)) && !(Rational(1) < value));
    return r;
}

