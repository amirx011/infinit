// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ----------------------------------------------------------- number theory

Result crtTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_crt");
    std::vector<Rational> moduli, residues;
    if (!parseRationalList(req.listText("moduli", "3,5,7"), &moduli) ||
        !parseRationalList(req.listText("residues", "2,3,2"), &residues)) {
        return codedFailure("bad_arguments");
    }
    if (moduli.empty() || moduli.size() != residues.size()) {
        return codedFailure("bad_arguments");
    }
    std::vector<Congruence> equations;
    for (std::size_t i = 0; i < moduli.size(); ++i) {
        if (moduli[i].d != 1 || residues[i].d != 1) {
            return codedFailure("bad_arguments");
        }
        if (moduli[i].n <= 0) return codedFailure("bad_arguments");
        equations.push_back(Congruence{residues[i].n, moduli[i].n});
    }
    Congruence solution;
    if (!infinit::discrete::solveGeneralCRT(equations, &solution)) {
        return codedFailure("bad_arguments");
    }
    std::string system;
    for (std::size_t i = 0; i < equations.size(); ++i) {
        if (i) system += ", ";
        system += "x = " + std::to_string(equations[i].rem) + " (mod " +
                  std::to_string(equations[i].mod) + ")";
    }
    addStep(r, "step.title.read_the_inputs", Sym(system),
            "step.note.standard_definition");
    answerText(r, "x \u2261 " + std::to_string(solution.rem) + " (mod " +
                      std::to_string(solution.mod) + ")",
               "x \\equiv " + std::to_string(solution.rem) + " \\pmod{" +
                   std::to_string(solution.mod) + "}");
    addCheck(r, "check.values_are_consistent", solution.mod > 0, "", "{}",
             "modulus " + std::to_string(solution.mod));
    return r;
}

Result modInverseTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_modinv");
    long long a = 0, m = 0;
    if (!intParam(req, "a", 3, &a) || !intParam(req, "m", 11, &m)) {
        return codedFailure("bad_arguments");
    }
    if (m <= 1) return codedFailure("bad_arguments");
    long long inv = 0;
    if (!infinit::discrete::modInverse(a, m, &inv)) {
        return codedFailure("bad_arguments");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("a * a^{-1} = 1 (mod m)"), "step.note.standard_definition");
    answerExact(r, Rational(inv), std::to_string(a) + "^{-1} \\equiv " +
                                      std::to_string(inv) + " \\pmod{" +
                                      std::to_string(m) + "}");
    // Normalise a into [0, m) and multiply without the int64 overflow that a
    // raw (a % m) * inv would hit for large moduli.
    long long residue = 0;
    if (!infinit::discrete::modMultiply(a, inv, m, &residue)) {
        return codedFailure("bad_arguments");
    }
    addCheck(r, "check.values_are_consistent", residue == 1 % m);
    return r;
}

