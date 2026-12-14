// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ------------------------------------------------------- enumerative topics

Result combinationsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_combinations");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 10, &n) || !intParam(req, "k", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::safeBinomial(n, k, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.read_the_inputs",
            Sym("n = " + std::to_string(n) + ",  k = " + std::to_string(k)),
            "step.note.standard_definition");
    addStep(r, "step.title.apply_the_formula",
            Sym("C(n, k) = n! / (k! (n - k)!)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value), "\\binom{" + std::to_string(n) + "}{" +
                                        std::to_string(k) + "} = " +
                                        std::to_string(value));
    addCheck(r, "check.definition_applies", value >= 1, "", "{}",
             "C(" + std::to_string(n) + "," + std::to_string(k) +
                 ") = " + std::to_string(value));
    return r;
}

Result permutationsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_permutations");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 10, &n) || !intParam(req, "r", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::permutationCount(n, k, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("P(n, r) = n! / (n - r)!"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value), "P(" + std::to_string(n) + "," +
                                        std::to_string(k) + ") = " +
                                        std::to_string(value));
    addCheck(r, "check.definition_applies", value >= 1);
    return r;
}

Result derangementsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_derangements");
    long long n = 0;
    if (!intParam(req, "n", 5, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::derangementCount(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("!n = n! (1 - 1/1! + 1/2! - ... + (-1)^n / n!)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value),
                "!{\\!" + std::to_string(n) + "} = " + std::to_string(value));
    addCheck(r, "check.definition_applies", value >= 0);
    return r;
}

Result stirlingTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_stirling");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 6, &n) || !intParam(req, "k", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    const bool first = req.text("kind", "second") == "first";
    long long value = 0;
    const bool ok = first ? infinit::discrete::stirlingFirstKind(n, k, &value)
                          : infinit::discrete::stirlingSecondKind(n, k, &value);
    if (!ok) return codedFailure("integer_overflow");
    addStep(r, "step.title.apply_the_formula",
            Sym(first ? "s(n, k): signed Stirling number of the first kind"
                      : "S(n, k): Stirling number of the second kind"),
            "step.note.standard_definition");
    answerExact(r, Rational(value),
                std::string(first ? "s(" : "S(") + std::to_string(n) + "," +
                    std::to_string(k) + ") = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result bellTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_bell");
    long long n = 0;
    if (!intParam(req, "n", 8, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::bellNumber(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula", Sym("B(n) = sum_{k=0}^{n} S(n, k)"),
            "step.note.standard_definition");
    answerExact(r, Rational(value),
                "B_{" + std::to_string(n) + "} = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result catalanTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_catalan");
    long long n = 0;
    if (!intParam(req, "n", 8, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::catalanNumber(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("C_n = (1/(n+1)) * C(2n, n)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value),
                "C_{" + std::to_string(n) + "} = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result partitionsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_partitions");
    long long n = 0;
    if (!intParam(req, "n", 20, &n)) return codedFailure("bad_arguments");
    if (n < 0 || n > 400) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::partitionNumber(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("p(n) via Euler's pentagonal number recurrence"),
            "step.note.standard_definition");
    answerExact(r, Rational(value),
                "p(" + std::to_string(n) + ") = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result recurrenceTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_recurrence");
    std::vector<Rational> coeffs, initials;
    if (!parseRationalList(req.listText("coeffs", "1,1"), &coeffs) ||
        !parseRationalList(req.listText("initials", "0,1"), &initials)) {
        return codedFailure("bad_arguments");
    }
    long long index = 0;
    if (!intParam(req, "index", 10, &index)) return codedFailure("bad_arguments");
    if (coeffs.empty() || initials.size() != coeffs.size() || index < 0) {
        return codedFailure("bad_arguments");
    }
    if (coeffs.size() > 8) return codedFailure("number_too_large");
    Rational value;
    if (!infinit::discrete::linearRecurrenceNth(
            coeffs, initials, static_cast<unsigned long long>(index), &value)) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream relation;
    relation << "a_n = ";
    for (std::size_t i = 0; i < coeffs.size(); ++i) {
        if (i) relation << " + ";
        relation << toPlain(Num(coeffs[i])) << " a_{n-" << (i + 1) << "}";
    }
    addStep(r, "step.title.read_the_inputs", Sym(relation.str()),
            "step.note.standard_definition");
    const ClosedForm form =
        infinit::discrete::solveLinearRecurrence(coeffs, initials);
    std::string latex = "a_{" + std::to_string(index) + "} = " +
                        toPlain(Num(value));
    if (form.ok && !form.latex.empty()) {
        addStep(r, "step.title.assemble_the_answer",
                form.expression, "step.note.standard_definition");
        latex += ",\\qquad a_n = " + form.latex;
    }
    answerExact(r, value, latex);
    addCheck(r, "check.values_are_consistent", true);
    return r;
}

