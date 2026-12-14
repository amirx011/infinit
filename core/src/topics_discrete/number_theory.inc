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
    std::string system;
    for (std::size_t i = 0; i < equations.size(); ++i) {
        if (i) system += ", ";
        system += "x = " + std::to_string(equations[i].rem) + " (mod " +
                  std::to_string(equations[i].mod) + ")";
    }
    addStep(r, "step.title.read_the_inputs", Sym(system),
            "step.note.standard_definition");

    // Merge the congruences pairwise.  The running modulus is the lcm of the
    // moduli seen so far; a pair is solvable exactly when gcd(M, m) divides
    // r - R.  Keeping the merge here lets each inverse be shown as a step.
    long long M = equations[0].mod;
    long long R = ((equations[0].rem % M) + M) % M;
    bool allInversesOk = true;
    for (std::size_t i = 1; i < equations.size(); ++i) {
        const long long m = equations[i].mod;
        const long long residue = ((equations[i].rem % m) + m) % m;
        const long long g = std::gcd(M, m);
        const __int128 delta =
            static_cast<__int128>(residue) - static_cast<__int128>(R);
        if (delta % g != 0) {
            Result fail = codedFailure("inconsistent_congruences");
            fail.errorDetail =
                "x = " + std::to_string(R) + " (mod " + std::to_string(M) +
                ") and x = " + std::to_string(residue) + " (mod " +
                std::to_string(m) + ") differ by " +
                std::to_string(static_cast<long long>(delta)) +
                ", which is not a multiple of gcd = " + std::to_string(g);
            return fail;
        }
        const long long Mg = M / g;
        const long long mg = m / g;
        long long inverse = 0, coefficient = 0, gcdValue = 0;
        if (!infinit::discrete::extendedGcd(Mg, mg, &gcdValue, &inverse,
                                            &coefficient) ||
            gcdValue != 1) {
            return codedFailure("integer_overflow");
        }
        inverse %= mg;
        if (inverse < 0) inverse += mg;
        const bool inverseOk =
            mg == 1 ||
            (static_cast<__int128>(Mg) * inverse) % mg == 1;
        if (!inverseOk) return codedFailure("integer_overflow");
        allInversesOk = allInversesOk && inverseOk;

        // The extended-Euclid table behind this inverse, one line per
        // division.  It uses the same pair as `extendedGcd`, independently.
        std::ostringstream euclid;
        euclid << "extended Euclid(" << Mg << ", " << mg << "): ";
        long long euclidA = Mg, euclidB = mg;
        while (euclidB != 0) {
            const long long quotient = euclidA / euclidB;
            const long long remainder = euclidA % euclidB;
            euclid << euclidA << " = " << quotient << "*" << euclidB
                   << (remainder < 0 ? " - " : " + ")
                   << std::llabs(remainder) << "; ";
            euclidA = euclidB;
            euclidB = remainder;
        }
        euclid << "gcd = " << euclidA << ", inverse of " << Mg << " mod "
               << mg << " = " << inverse;
        addStep(r, "step.title.discrete_crt_euclid", Sym(euclid.str()),
                "step.note.discrete_crt_euclid");
        __int128 coeff = delta / g;
        coeff %= mg;
        if (coeff < 0) coeff += mg;
        __int128 k = (coeff * static_cast<__int128>(inverse)) % mg;
        if (k < 0) k += mg;
        const __int128 lcm = static_cast<__int128>(Mg) * m;
        if (lcm > std::numeric_limits<long long>::max()) {
            return codedFailure("integer_overflow");
        }
        __int128 merged = (static_cast<__int128>(R) + k * M) % lcm;
        if (merged < 0) merged += lcm;

        addStep(r, "step.title.discrete_crt_merge",
                Sym("gcd(" + std::to_string(M) + ", " + std::to_string(m) +
                    ") = " + std::to_string(g) + ", inverse of " +
                    std::to_string(Mg) + " mod " + std::to_string(mg) +
                    " = " + std::to_string(inverse) + ", x = " +
                    std::to_string(static_cast<long long>(merged)) +
                    " (mod " + std::to_string(static_cast<long long>(lcm)) +
                    ")"),
                "step.note.discrete_crt_merge");
        M = static_cast<long long>(lcm);
        R = static_cast<long long>(merged);
    }

    // The same system through the library must agree with the traced merge.
    Congruence solution;
    if (!infinit::discrete::solveGeneralCRT(equations, &solution)) {
        return codedFailure("inconsistent_congruences");
    }
    const bool agrees = solution.rem == R && solution.mod == M;
    bool satisfies = agrees;
    for (const auto& equation : equations) {
        const long long residue =
            ((equation.rem % equation.mod) + equation.mod) % equation.mod;
        if (R % equation.mod != residue) satisfies = false;
    }
    answerText(r, "x \u2261 " + std::to_string(R) + " (mod " +
                      std::to_string(M) + ")",
               "x \\equiv " + std::to_string(R) + " \\pmod{" +
                   std::to_string(M) + "}");
    addCheck(r, "check.discrete_crt_solution", satisfies);
    addCheck(r, "check.discrete_crt_modulus", agrees && M > 0);
    addCheck(r, "check.discrete_crt_inverse", allInversesOk);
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

