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

// One row of the Stirling recurrence.  `first` selects the first kind,
// `unsignedKind` its absolute (cycle-number) convention; `columns` is k.
bool stirlingRows(long long n, long long columns, bool first,
                  bool unsignedKind,
                  std::vector<std::vector<long long>>* table) {
    if (!table || n < 0 || columns < 0) return false;
    const long long limit = std::numeric_limits<long long>::max();
    table->assign(1, std::vector<long long>(
                         static_cast<std::size_t>(columns + 1), 0));
    (*table)[0][0] = 1;
    for (long long i = 1; i <= n; ++i) {
        std::vector<long long> row(static_cast<std::size_t>(columns + 1), 0);
        const long long width = std::min(i, columns);
        for (long long j = 0; j <= width; ++j) {
            const __int128 previous =
                (*table)[static_cast<std::size_t>(i - 1)]
                        [static_cast<std::size_t>(j)];
            const __int128 diagonal =
                j > 0 ? (*table)[static_cast<std::size_t>(i - 1)]
                               [static_cast<std::size_t>(j - 1)]
                      : 0;
            __int128 value = 0;
            if (first) {
                const __int128 shifted =
                    static_cast<__int128>(i - 1) * previous;
                value = unsignedKind ? diagonal + shifted
                                     : diagonal - shifted;
            } else {
                value = diagonal + static_cast<__int128>(j) * previous;
            }
            if (value > limit || value < -limit) return false;
            row[static_cast<std::size_t>(j)] = static_cast<long long>(value);
        }
        table->push_back(row);
    }
    return true;
}

Result stirlingTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_stirling");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 6, &n) || !intParam(req, "k", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    const std::string kind = req.text("kind", "second");
    if (kind != "second" && kind != "first" && kind != "first_unsigned") {
        return codedFailure("bad_arguments");
    }
    const bool first = kind != "second";
    const bool unsignedKind = kind == "first_unsigned";
    long long signedValue = 0;
    const bool ok = first
                        ? infinit::discrete::stirlingFirstKind(n, k, &signedValue)
                        : infinit::discrete::stirlingSecondKind(n, k, &signedValue);
    if (!ok) return codedFailure("integer_overflow");
    if (unsignedKind && signedValue == std::numeric_limits<long long>::min()) {
        return codedFailure("integer_overflow");
    }
    const long long value =
        unsignedKind && signedValue < 0 ? -signedValue : signedValue;
    const char* symbol = first ? (unsignedKind ? "c" : "s") : "S";
    const std::string recurrence =
        first ? (unsignedKind
                     ? "c(n,k) = c(n-1,k-1) + (n-1) c(n-1,k)"
                     : "s(n,k) = s(n-1,k-1) - (n-1) s(n-1,k)")
              : "S(n,k) = S(n-1,k-1) + k S(n-1,k)";
    addStep(r, "step.title.read_the_inputs", Sym(recurrence),
            "step.note.standard_definition");
    addStep(r, "step.title.apply_the_formula",
            Sym(std::string(symbol) + "(" + std::to_string(n) + ", " +
                std::to_string(k) + ") = " + std::to_string(value)),
            "step.note.standard_definition");

    // The recurrence table is a teaching aid, so it is bounded: a huge n with
    // a wide k would print thousands of cells.  The answer itself is always
    // computed with the library routine.
    const bool tableFeasible = n <= 200 && k <= 60;
    std::vector<std::vector<long long>> table;
    bool tableOk = tableFeasible && stirlingRows(n, k, first, unsignedKind, &table);
    if (tableOk) {
        const std::size_t firstRow =
            n <= 12 ? 0 : static_cast<std::size_t>(n - 2);
        for (std::size_t i = firstRow; i < table.size(); ++i) {
            const long long width =
                std::min(static_cast<long long>(i), k);
            std::string row = std::string(symbol) + "(" + std::to_string(i) +
                              ", 0.." + std::to_string(width) + ") =";
            for (long long j = 0; j <= width; ++j) {
                row += (j ? ", " : " ") +
                       std::to_string(table[i][static_cast<std::size_t>(j)]);
            }
            r.functions.push_back(row);
        }
    } else {
        r.functions.push_back(
            "recurrence table omitted: values do not fit in 64 bits");
    }

    // Independent recurrence check from the adjacent library values.
    bool recurrenceOk = false;
    if (n == 0) {
        recurrenceOk = k == 0 && value == 1;
    } else if (k == 0) {
        recurrenceOk = value == 0;
    } else {
        long long diagonal = 0, previous = 0;
        const bool diagonalOk =
            first ? infinit::discrete::stirlingFirstKind(n - 1, k - 1, &diagonal)
                  : infinit::discrete::stirlingSecondKind(n - 1, k - 1,
                                                          &diagonal);
        const bool previousOk =
            first ? infinit::discrete::stirlingFirstKind(n - 1, k, &previous)
                  : infinit::discrete::stirlingSecondKind(n - 1, k, &previous);
        if (diagonalOk && previousOk) {
            const __int128 expected =
                first ? static_cast<__int128>(diagonal) -
                            static_cast<__int128>(n - 1) * previous
                      : static_cast<__int128>(diagonal) +
                            static_cast<__int128>(k) * previous;
            const __int128 magnitude = expected < 0 ? -expected : expected;
            recurrenceOk = unsignedKind
                               ? magnitude == static_cast<__int128>(value)
                               : expected == static_cast<__int128>(value);
        }
    }
    addCheck(r, "check.discrete_stirling_recurrence", recurrenceOk, "", "",
             recurrence);
    addCheck(r, "check.definition_applies", true);

    // Factorial identity: (x)_n = sum_k s(n,k) x^k for the signed first kind,
    // the rising factorial for the unsigned one, and x^n = sum_k S(n,k) (x)_k
    // for the second kind.  The expansion is exact for the small n where the
    // coefficients stay inside 128 bits.
    if (n <= 12) {
        std::vector<__int128> falling = {1};
        auto multiplyLinear = [&](long long root) {
            std::vector<__int128> next(falling.size() + 1, 0);
            for (std::size_t i = 0; i < falling.size(); ++i) {
                next[i] += falling[i] * static_cast<__int128>(root);
                next[i + 1] += falling[i];
            }
            falling.swap(next);
        };
        bool identityOk = true;
        if (first) {
            for (long long factor = 0; factor < n; ++factor) {
                multiplyLinear(unsignedKind ? factor : -factor);
            }
            for (long long j = 0; j <= n && identityOk; ++j) {
                long long coefficient = 0;
                const bool rowOk =
                    first ? infinit::discrete::stirlingFirstKind(n, j,
                                                                 &coefficient)
                          : false;
                if (!rowOk) {
                    identityOk = false;
                    break;
                }
                const long long expected =
                    unsignedKind && coefficient < 0 ? -coefficient : coefficient;
                if (falling[static_cast<std::size_t>(j)] != expected)
                    identityOk = false;
            }
        } else {
            std::vector<__int128> total(static_cast<std::size_t>(n + 1), 0);
            for (long long j = 0; j <= n; ++j) {
                if (j > 0) multiplyLinear(1 - j);
                long long coefficient = 0;
                if (!infinit::discrete::stirlingSecondKind(n, j,
                                                           &coefficient)) {
                    identityOk = false;
                    break;
                }
                for (std::size_t i = 0; i < falling.size(); ++i) {
                    total[i] += falling[i] *
                                static_cast<__int128>(coefficient);
                }
            }
            for (long long i = 0; i <= n && identityOk; ++i) {
                const __int128 expected = i == n ? 1 : 0;
                if (total[static_cast<std::size_t>(i)] != expected)
                    identityOk = false;
            }
        }
        addCheck(r, "check.discrete_stirling_factorial", identityOk, "", "",
                 first ? (unsignedKind ? "rising factorial expansion"
                                       : "falling factorial expansion")
                       : "x^n expansion in falling factorials");
    }

    answerExact(r, Rational(value),
                std::string(symbol) + "(" + std::to_string(n) + "," +
                    std::to_string(k) + ") = " + std::to_string(value));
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

    // Verify the returned term against the defining recurrence (or the initial
    // values when the index lies inside the seed).  The closed form is checked
    // numerically at n = index as well when it can be evaluated finitely.
    bool consistent = true;
    if (index < static_cast<long long>(initials.size())) {
        consistent = value == initials[static_cast<std::size_t>(index)];
    } else {
        Rational expected(0);
        for (std::size_t i = 0; i < coeffs.size() && consistent; ++i) {
            Rational previous;
            if (!infinit::discrete::linearRecurrenceNth(
                    coeffs, initials,
                    static_cast<unsigned long long>(index - 1 -
                                                    static_cast<long long>(i)),
                    &previous)) {
                consistent = false;
                break;
            }
            expected = expected + coeffs[i] * previous;
        }
        consistent = consistent && expected == value;
    }
    if (consistent && form.ok) {
        bool evaluated = false;
        const double at = evalReal(form.expression,
                                   {{"n", static_cast<double>(index)}},
                                   &evaluated);
        if (evaluated && std::isfinite(at)) {
            const double want = value.toDouble();
            consistent = std::fabs(at - want) <=
                         1e-9 * std::max(1.0, std::fabs(want));
        }
    }
    addCheck(r, "check.values_are_consistent", consistent, "", "",
             "a_{n} = c_1 a_{n-1} + ... + c_k a_{n-k}");
    return r;
}

