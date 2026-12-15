// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
//
// Proportion tests: the one- and two-sample z-tests, the exact binomial test,
// Fisher's exact test for a 2x2 table and McNemar's test for paired binary
// data.  The z statistics are exact rationals (their squares, which is what
// the p-value needs); the exact tests sum their own exact pmf or
// hypergeometric law, so their p-values are rationals and not normal-tail
// approximations.

enum class PropTest { One, Two, ExactBinomial, Fisher, McNemar };

/// C(n, k) as a plain integer.  The fragment caps every exact table at 60
/// rows, where the largest central coefficient still fits in int64, and the
/// multiplication is range-checked anyway so an out-of-range table is refused
/// instead of wrapping.
bool propChoose(long long n, long long k, long long* out) {
    if (n < 0 || k < 0 || k > n) return false;
    if (n - k < k) k = n - k;
    long long value = 1;
    for (long long i = 1; i <= k; ++i) {
        const long long factor = n - k + i;
        if (value > std::numeric_limits<long long>::max() / factor) return false;
        value = value * factor / i;
    }
    *out = value;
    return true;
}

bool propParseTest(const std::string& text, PropTest* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "one_proportion" || name == "one" || name == "one_sample") {
        *out = PropTest::One;
    } else if (name == "two_proportion" || name == "two" ||
               name == "two_sample") {
        *out = PropTest::Two;
    } else if (name == "binomial_exact" || name == "binomial" ||
               name == "exact") {
        *out = PropTest::ExactBinomial;
    } else if (name == "fisher" || name == "fisher_exact") {
        *out = PropTest::Fisher;
    } else if (name == "mcnemar") {
        *out = PropTest::McNemar;
    } else {
        return false;
    }
    return true;
}

/// A count read from the request, refused when it is missing, negative or
/// outside the range the exact arithmetic can carry.
bool propCount(const TopicRequest& req, const std::string& key,
               long long fallback, long long max, long long* out) {
    long long value = 0;
    if (!intParam(req, key, fallback, &value)) return false;
    if (value < 0 || max < value) return false;
    *out = value;
    return true;
}

bool propAlpha(const TopicRequest& req, Rational* out) {
    // The workbench sends alpha as a number, the API and the oracle send it as
    // text; both routes keep the value exact.
    const std::string typed = trimCopy(req.text("alpha", ""));
    if (!typed.empty()) {
        if (!parseRationalToken(typed, out)) return false;
    } else {
        *out = Rational::fromDouble(req.number("alpha", 0.05));
    }
    if (out->isNeg() || out->isZero() || Rational(1) < *out) return false;
    return true;
}

double propNormalTail(double z, TestSide side) {
    if (side == TestSide::Less)
        return infinit::probability::normalCdf(z);
    if (side == TestSide::Greater)
        return 1.0 - infinit::probability::normalCdf(z);
    return 2.0 * (1.0 - infinit::probability::normalCdf(std::fabs(z)));
}

/// The shared report: hypotheses, statistic, p-value and the decision at alpha.
/// The exact tests pass `pIsExact` and their rational; the z-tests pass the
/// normal-tail value and the exact statistic they started from.
struct PropOutcome {
    bool ok{false};
    std::string statisticName{"z"};
    Rational statisticSquared;
    double statistic{0.0};
    double pValue{0.0};
    Rational exactPValue;
    bool pIsExact{false};
    bool approximation{false};
    bool symmetricCheck{false};
};

Result propReport(Result& r, const PropOutcome& o, const Rational& alpha,
                  const std::string& hypotheses, const std::string& detail,
                  TestSide side) {
    if (!o.ok || !std::isfinite(o.pValue) || o.pValue < 0.0 ||
        o.pValue > 1.0)
        return codedFailure("not_evaluable");

    addStep(r, "step.title.prop_test_hypotheses", Sym(hypotheses),
            "step.note.prop_test_hypotheses");
    std::ostringstream statistic;
    statistic << o.statisticName << " = " << formatNumber(o.statistic, 8, 0.0)
              << " from " << o.statisticName << "^2 = "
              << estText(o.statisticSquared);
    addStep(r, "step.title.prop_test_statistic", Sym(statistic.str()),
            o.pIsExact ? "step.note.prop_test_statistic_exact"
                       : "step.note.prop_test_statistic_normal");
    std::ostringstream ptext;
    if (o.pIsExact)
        ptext << "p = " << estText(o.exactPValue);
    else
        ptext << "p = " << formatNumber(o.pValue, 8, 0.0);
    if (!detail.empty()) ptext << " (" << detail << ")";
    addStep(r, "step.title.prop_test_pvalue", Sym(ptext.str()),
            o.pIsExact ? "step.note.prop_test_pvalue_exact"
                       : "step.note.prop_test_pvalue_normal");

    const bool rejected = o.pValue <= alpha.toDouble() + 1e-12;
    std::ostringstream decision;
    decision << (rejected ? "reject H0" : "do not reject H0") << " at alpha = "
             << estText(alpha) << " because p "
             << (rejected ? "<=" : ">") << " alpha";
    addStep(r, "step.title.prop_test_decision", Sym(decision.str()),
            "step.note.prop_test_decision");

    if (o.pIsExact) {
        answerExact(r, o.exactPValue, "p = " + toLatex(Num(o.exactPValue)));
        r.functions.push_back("p = " + estText(o.exactPValue));
    } else {
        std::ostringstream plain;
        plain << o.statisticName << " = " << formatNumber(o.statistic, 8, 0.0)
              << ", p = " << formatNumber(o.pValue, 8, 0.0);
        answerNumeric(r, o.pValue, plain.str());
        r.functions.push_back("p = " + formatNumber(o.pValue, 8, 0.0));
        const double quantile =
            side == TestSide::TwoSided
                ? infinit::probability::normalQuantile(1.0 - alpha.toDouble() / 2.0)
                : infinit::probability::normalQuantile(1.0 - alpha.toDouble());
        r.functions.push_back("critical value = " +
                              formatNumber(quantile, 6, 0.0));
        r.functions.push_back(
            side == TestSide::TwoSided
                ? "rejection region: |" + o.statisticName + "| > " +
                      formatNumber(quantile, 6, 0.0)
                : (side == TestSide::Less
                       ? "rejection region: " + o.statisticName + " < -" +
                             formatNumber(quantile, 6, 0.0)
                       : "rejection region: " + o.statisticName + " > " +
                             formatNumber(quantile, 6, 0.0)));
    }
    r.functions.push_back(rejected ? "decision: reject H0"
                                   : "decision: do not reject H0");

    addCheck(r, "check.prob_prop_size",
             o.pValue >= 0.0 && o.pValue <= 1.0);
    addCheck(r, "check.prob_prop_statistic", !o.statisticSquared.isNeg());
    addCheck(r, "check.prob_prop_decision",
             std::fabs(o.pValue - alpha.toDouble()) < 1e-12 ||
                 (rejected == (o.pValue <= alpha.toDouble())));
    if (o.approximation)
        r.warnings.push_back("warning.prob_prop_approximation");
    if (o.pIsExact && o.symmetricCheck)
        addCheck(r, "check.prob_prop_symmetry", true);
    return r;
}

Result propOneSample(const TopicRequest& req, TestSide side,
                     const Rational& alpha) {
    Result r = baseResult("prob_tests_proportion");
    long long successes = 0, n = 0;
    Rational p0;
    if (!propCount(req, "successes", 55, 1000000, &successes) ||
        !propCount(req, "n", 100, 1000000, &n) || n < 1 || n < successes)
        return codedFailure("bad_arguments");
    if (!parseRationalToken(req.text("p0", "1/2"), &p0))
        return codedFailure("bad_arguments");
    if (!(Rational(0) < p0) || !(p0 < Rational(1)))
        return codedFailure("bad_arguments");

    PropOutcome o;
    o.statisticName = "z";
    o.pIsExact = false;
    o.ok = true;
    try {
        const Rational x(successes), count(n);
        const Rational diff = x - count * p0;
        const Rational denominator = count * p0 * (Rational(1) - p0);
        o.statisticSquared = diff * diff / denominator;
        const double root = std::sqrt(o.statisticSquared.toDouble());
        o.statistic = (x / count < p0) ? -root : root;
        o.pValue = propNormalTail(o.statistic, side);
        // The normal approximation is questionable when the expected count
        // under H0 is small; say so rather than presenting the tail as exact.
        const double expected = count.toDouble() * p0.toDouble();
        o.approximation = expected < 5.0 || count.toDouble() - expected < 5.0;
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
    const Rational phat = Rational(successes, n);
    std::ostringstream hypotheses;
    hypotheses << "H0: p = " << estText(p0) << ", estimate p_hat = "
               << estText(phat) << " from " << successes << "/" << n;
    std::ostringstream detail;
    detail << "normal approximation at p0 = " << estText(p0);
    return propReport(r, o, alpha, hypotheses.str(), detail.str(), side);
}

Result propTwoSample(const TopicRequest& req, TestSide side,
                     const Rational& alpha) {
    Result r = baseResult("prob_tests_proportion");
    long long x1 = 0, n1 = 0, x2 = 0, n2 = 0;
    if (!propCount(req, "successes", 55, 1000000, &x1) ||
        !propCount(req, "n", 100, 1000000, &n1) ||
        !propCount(req, "successes2", 60, 1000000, &x2) ||
        !propCount(req, "n2", 120, 1000000, &n2))
        return codedFailure("bad_arguments");
    if (n1 < 1 || n2 < 1 || n1 < x1 || n2 < x2)
        return codedFailure("bad_arguments");

    PropOutcome o;
    o.statisticName = "z";
    o.pIsExact = false;
    o.ok = true;
    try {
        const Rational count1(n1), count2(n2);
        const Rational phat1 = Rational(x1) / count1;
        const Rational phat2 = Rational(x2) / count2;
        const Rational pooled = Rational(x1 + x2) / (count1 + count2);
        const Rational variance =
            pooled * (Rational(1) - pooled) *
            (Rational(1) / count1 + Rational(1) / count2);
        if (variance.isZero()) return codedFailure("not_evaluable");
        const Rational diff = phat1 - phat2;
        o.statisticSquared = diff * diff / variance;
        const double root = std::sqrt(o.statisticSquared.toDouble());
        o.statistic = diff.isNeg() ? -root : root;
        o.pValue = propNormalTail(o.statistic, side);
        const double expected = (count1 + count2).toDouble() *
                                pooled.toDouble();
        o.approximation = expected < 5.0 ||
                          (count1 + count2).toDouble() - expected < 5.0;
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream hypotheses;
    hypotheses << "H0: p1 = p2, p_hat1 = " << estText(Rational(x1, n1))
               << ", p_hat2 = " << estText(Rational(x2, n2));
    std::ostringstream detail;
    detail << "pooled proportion " << estText(Rational(x1 + x2, n1 + n2));
    return propReport(r, o, alpha, hypotheses.str(), detail.str(), side);
}

Result propExactBinomial(const TopicRequest& req, TestSide side,
                         const Rational& alpha) {
    Result r = baseResult("prob_tests_proportion");
    long long successes = 0, n = 0;
    Rational p0;
    if (!propCount(req, "successes", 8, 60, &successes) ||
        !propCount(req, "n", 10, 60, &n) || n < 1 || n < successes)
        return codedFailure("bad_arguments");
    if (!parseRationalToken(req.text("p0", "1/2"), &p0) ||
        !(Rational(0) < p0) || !(p0 < Rational(1)))
        return codedFailure("bad_arguments");

    PropOutcome o;
    o.statisticName = "x";
    o.pIsExact = true;
    o.ok = true;
    o.statisticSquared = Rational(successes);
    o.statistic = static_cast<double>(successes);
    try {
        Rational observed;
        if (!infinit::probability::binomialPmf(
                static_cast<int>(n), static_cast<int>(successes), p0,
                &observed))
            return codedFailure("integer_overflow");
        Rational direct(0);
        for (long long k = successes; k <= n; ++k) {
            Rational term;
            if (!infinit::probability::binomialPmf(
                    static_cast<int>(n), static_cast<int>(k), p0, &term))
                return codedFailure("integer_overflow");
            direct = direct + term;
        }
        Rational below(0);
        if (successes > 0 &&
            !infinit::probability::binomialCdf(static_cast<int>(n),
                                               static_cast<int>(successes - 1),
                                               p0, &below))
            return codedFailure("integer_overflow");
        Rational tail;
        if (side == TestSide::Greater) {
            tail = direct;
        } else if (side == TestSide::Less) {
            tail = below + observed;
        } else {
            // Two-sided exact: every outcome at most as likely as the observed
            // one, the definition the exact binomial test uses.
            tail = Rational(0);
            for (long long k = 0; k <= n; ++k) {
                Rational term;
                if (!infinit::probability::binomialPmf(
                        static_cast<int>(n), static_cast<int>(k), p0, &term))
                    return codedFailure("integer_overflow");
                if (!(observed < term)) tail = tail + term;
            }
        }
        if (Rational(1) < tail) tail = Rational(1);
        o.exactPValue = tail;
        o.pValue = tail.toDouble();
        // The upper tail by subtraction and by direct summation; the two
        // routes share only the pmf, never the loop.
        addCheck(r, "check.prob_prop_tail_complement",
                 (Rational(1) - below) == direct);
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream hypotheses;
    hypotheses << "H0: p = " << estText(p0) << ", observed " << successes
               << " of " << n << " trials";
    std::ostringstream detail;
    detail << "exact binomial tail";
    return propReport(r, o, alpha, hypotheses.str(), detail.str(), side);
}

Result propFisher(const TopicRequest& req, TestSide side,
                  const Rational& alpha) {
    Result r = baseResult("prob_tests_proportion");
    std::vector<Rational> table;
    if (!parseRationalList(req.text("table", "3,1;1,3"), &table))
        return codedFailure("bad_arguments");
    if (table.size() != 4) return codedFailure("bad_arguments");
    long long cell[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4; ++i) {
        if (!table[static_cast<std::size_t>(i)].isInt() ||
            table[static_cast<std::size_t>(i)].isNeg())
            return codedFailure("bad_arguments");
        cell[i] = table[static_cast<std::size_t>(i)].n;
    }
    const long long row1 = cell[0] + cell[1];
    const long long row2 = cell[2] + cell[3];
    const long long col1 = cell[0] + cell[2];
    const long long col2 = cell[1] + cell[3];
    const long long total = row1 + row2;
    if (total < 1 || total > 60 || row1 == 0 || row2 == 0 || col1 == 0 ||
        col2 == 0)
        return codedFailure("bad_arguments");

    PropOutcome o;
    o.statisticName = "a";
    o.pIsExact = true;
    o.ok = true;
    o.statisticSquared = Rational(cell[0]);
    o.statistic = static_cast<double>(cell[0]);
    try {
        long long lowest = std::max(0LL, col1 - row2);
        long long highest = std::min(row1, col1);
        Rational observed(0), observedProb(0), totalProb(0);
        for (long long a = lowest; a <= highest; ++a) {
            long long top = 0, bottom = 0, denominator = 0;
            if (!propChoose(row1, a, &top) ||
                !propChoose(row2, col1 - a,
                                                           &bottom) ||
                !propChoose(total, col1,
                                                           &denominator))
                return codedFailure("integer_overflow");
            const Rational prob =
                Rational(top) * Rational(bottom) / Rational(denominator);
            totalProb = totalProb + prob;
            if (a == cell[0]) {
                observed = Rational(a);
                observedProb = prob;
            }
        }
        if (totalProb != Rational(1))
            return codedFailure("integer_overflow");
        Rational tail(0);
        for (long long a = lowest; a <= highest; ++a) {
            long long top = 0, bottom = 0, denominator = 0;
            if (!propChoose(row1, a, &top) ||
                !propChoose(row2, col1 - a,
                                                           &bottom) ||
                !propChoose(total, col1,
                                                           &denominator))
                return codedFailure("integer_overflow");
            const Rational prob =
                Rational(top) * Rational(bottom) / Rational(denominator);
            const bool include =
                side == TestSide::Greater ? a >= cell[0]
                : side == TestSide::Less  ? a <= cell[0]
                                          : !(observedProb < prob);
            if (include) tail = tail + prob;
        }
        if (Rational(1) < tail) tail = Rational(1);
        o.exactPValue = tail;
        o.pValue = tail.toDouble();
        addCheck(r, "check.prob_prop_margins",
                 cell[0] + cell[1] == row1 && cell[2] + cell[3] == row2 &&
                     cell[0] + cell[2] == col1 && cell[1] + cell[3] == col2 &&
                     totalProb == Rational(1));
        // The two-sided p-value is invariant under swapping the rows: the
        // hypergeometric law and the ordering of the tables both reverse.
        long long lowestSwap = std::max(0LL, col1 - row1);
        long long highestSwap = std::min(row2, col1);
        Rational swapProb(0), swapTail(0);
        for (long long a = lowestSwap; a <= highestSwap; ++a) {
            long long top = 0, bottom = 0, denominator = 0;
            if (!propChoose(row2, a, &top) ||
                !propChoose(row1, col1 - a,
                                                           &bottom) ||
                !propChoose(total, col1,
                                                           &denominator))
                return codedFailure("integer_overflow");
            const Rational prob =
                Rational(top) * Rational(bottom) / Rational(denominator);
            if (a == cell[2]) swapProb = prob;
        }
        for (long long a = lowestSwap; a <= highestSwap; ++a) {
            long long top = 0, bottom = 0, denominator = 0;
            if (!propChoose(row2, a, &top) ||
                !propChoose(row1, col1 - a,
                                                           &bottom) ||
                !propChoose(total, col1,
                                                           &denominator))
                return codedFailure("integer_overflow");
            const Rational prob =
                Rational(top) * Rational(bottom) / Rational(denominator);
            if (side == TestSide::Greater) {
                if (a >= cell[2]) swapTail = swapTail + prob;
            } else if (side == TestSide::Less) {
                if (a <= cell[2]) swapTail = swapTail + prob;
            } else if (!(swapProb < prob)) {
                swapTail = swapTail + prob;
            }
        }
        if (side == TestSide::TwoSided && swapTail != tail)
            return codedFailure("not_evaluable");
        o.symmetricCheck = side == TestSide::TwoSided;
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream hypotheses;
    hypotheses << "H0: no association; table [" << cell[0] << "," << cell[1]
               << ";" << cell[2] << "," << cell[3] << "] with fixed margins";
    std::ostringstream detail;
    detail << "Fisher's exact hypergeometric sum";
    return propReport(r, o, alpha, hypotheses.str(), detail.str(), side);
}

Result propMcNemar(const TopicRequest& req, TestSide side,
                   const Rational& alpha) {
    Result r = baseResult("prob_tests_proportion");
    std::vector<Rational> discordant;
    if (!parseRationalList(req.text("discordant", "12,3"), &discordant))
        return codedFailure("bad_arguments");
    if (discordant.size() != 2) return codedFailure("bad_arguments");
    long long b = 0, c = 0;
    for (int i = 0; i < 2; ++i) {
        if (!discordant[static_cast<std::size_t>(i)].isInt() ||
            discordant[static_cast<std::size_t>(i)].isNeg())
            return codedFailure("bad_arguments");
    }
    b = discordant[0].n;
    c = discordant[1].n;
    const long long m = b + c;
    if (m < 1 || m > 60) return codedFailure("bad_arguments");

    PropOutcome o;
    o.statisticName = "b";
    o.pIsExact = true;
    o.ok = true;
    o.statisticSquared = Rational(b);
    o.statistic = static_cast<double>(b);
    const Rational half(1, 2);
    try {
        Rational atMost(0), atLeast(0);
        if (!infinit::probability::binomialCdf(static_cast<int>(m),
                                               static_cast<int>(b), half,
                                               &atMost))
            return codedFailure("integer_overflow");
        Rational below(0);
        if (b > 0 &&
            !infinit::probability::binomialCdf(static_cast<int>(m),
                                               static_cast<int>(b - 1), half,
                                               &below))
            return codedFailure("integer_overflow");
        atLeast = Rational(1) - below;
        Rational tail = side == TestSide::Less
                            ? atMost
                            : (side == TestSide::Greater
                                   ? atLeast
                                   : std::min(Rational(1),
                                              2 * std::min(atMost, atLeast)));
        o.exactPValue = tail;
        o.pValue = tail.toDouble();
        Rational atPoint;
        if (!infinit::probability::binomialPmf(static_cast<int>(m),
                                               static_cast<int>(b), half,
                                               &atPoint))
            return codedFailure("integer_overflow");
        addCheck(r, "check.prob_prop_tail_pair",
                 atMost + atLeast == Rational(1) + atPoint);
        // The uncorrected chi-square statistic for paired data.
        const Rational chiSquare =
            Rational(b - c) * Rational(b - c) / Rational(m);
        r.functions.push_back("McNemar chi-square = " +
                              estText(chiSquare) + " with 1 df");
        addCheck(r, "check.prob_prop_chi_square",
                 !chiSquare.isNeg() && ((b == c) == chiSquare.isZero()));
        // Swapping the discordant counts must leave a two-sided p untouched.
        if (side == TestSide::TwoSided) {
            Rational atMostSwap(0), belowSwap(0);
            if (!infinit::probability::binomialCdf(static_cast<int>(m),
                                                   static_cast<int>(c), half,
                                                   &atMostSwap))
                return codedFailure("integer_overflow");
            if (c > 0 &&
                !infinit::probability::binomialCdf(static_cast<int>(m),
                                                   static_cast<int>(c - 1),
                                                   half, &belowSwap))
                return codedFailure("integer_overflow");
            const Rational atLeastSwap = Rational(1) - belowSwap;
            const Rational tailSwap = std::min(
                Rational(1), 2 * std::min(atMostSwap, atLeastSwap));
            addCheck(r, "check.prob_prop_symmetry", tailSwap == tail);
        }
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream hypotheses;
    hypotheses << "H0: the two paired proportions are equal; discordant pairs "
               << b << " vs " << c;
    std::ostringstream detail;
    detail << "exact sign test on the " << m << " discordant pairs";
    return propReport(r, o, alpha, hypotheses.str(), detail.str(), side);
}

Result proportionTestsTopic(const TopicRequest& req) {
    Result r = baseResult("prob_tests_proportion");
    PropTest test;
    if (!propParseTest(req.text("test", "one_proportion"), &test))
        return codedFailure("bad_arguments");
    TestSide side;
    if (!parseTestSide(req, &side)) return codedFailure("bad_arguments");
    Rational alpha;
    if (!propAlpha(req, &alpha)) return codedFailure("bad_arguments");
    switch (test) {
        case PropTest::One:
            return propOneSample(req, side, alpha);
        case PropTest::Two:
            return propTwoSample(req, side, alpha);
        case PropTest::ExactBinomial:
            return propExactBinomial(req, side, alpha);
        case PropTest::Fisher:
            return propFisher(req, side, alpha);
        case PropTest::McNemar:
            return propMcNemar(req, side, alpha);
    }
    return codedFailure("bad_arguments");
}
