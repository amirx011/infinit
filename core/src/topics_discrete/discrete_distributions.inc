// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// ---------------------------------------------------- discrete distributions

/// Numeric fallback for a PMF/CDF whose exact rational does not fit in int64.
/// The value is still the same probability, just no longer exact.
Result numericDistribution(Result& r, const std::string& label, double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.result_rounded_for_display");
    answerNumeric(r, value, label + " \\approx " + formatNumber(value, 10, 0.0));
    addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    return r;
}

// Log-space helpers: exact rationals stop fitting in int64 once n or k grows,
// but the probability itself is still well defined.
double logChooseD(int n, int k) {
    if (k < 0 || k > n) return -std::numeric_limits<double>::infinity();
    return std::lgamma(static_cast<double>(n) + 1.0) -
           std::lgamma(static_cast<double>(k) + 1.0) -
           std::lgamma(static_cast<double>(n - k) + 1.0);
}

double binomialPmfNumeric(int n, int k, double p) {
    if (p <= 0.0) return k == 0 ? 1.0 : 0.0;
    if (p >= 1.0) return k == n ? 1.0 : 0.0;
    return std::exp(logChooseD(n, k) +
                    static_cast<double>(k) * std::log(p) +
                    static_cast<double>(n - k) * std::log1p(-p));
}

double geometricPmfNumeric(int k, double p) {
    if (k < 1 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return k == 1 ? 1.0 : 0.0;
    // exp(log p + (k-1) log(1-p)) keeps a far tail finite where pow() would
    // underflow to zero.
    return std::exp(std::log(p) + static_cast<double>(k - 1) * std::log1p(-p));
}

double geometricCdfNumeric(int k, double p) {
    if (k < 1 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return 1.0;
    // 1 - (1-p)^k through expm1: for small p and k the subtraction would lose
    // every significant digit.
    return -std::expm1(static_cast<double>(k) * std::log1p(-p));
}

double negativeBinomialPmfNumeric(int failures, int successes, double p) {
    if (failures < 0 || successes <= 0 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return failures == 0 ? 1.0 : 0.0;
    // Evaluate in log space: exp(logChoose) can overflow while the outcome is
    // still a perfectly ordinary probability, and inf * 0 becomes NaN.
    const double logValue =
        logChooseD(failures + successes - 1, failures) +
        static_cast<double>(successes) * std::log(p) +
        static_cast<double>(failures) * std::log1p(-p);
    return std::exp(logValue);
}

double hypergeometricPmfNumeric(int population, int successes, int draws,
                                int observed) {
    return std::exp(logChooseD(successes, observed) +
                    logChooseD(population - successes, draws - observed) -
                    logChooseD(population, draws));
}

/// Exact finite sum of rational PMF terms.  The term cap keeps a tail from
/// stalling the request; the rational denominators overflow long before a
/// thousand terms anyway, so the caller falls back to the numeric CDF.
bool exactNegativeBinomialCdf(int failures, int successes, const Rational& p,
                              Rational* out) {
    if (failures < 0 || successes < 1) return false;
    // With p = 0 a success never arrives, so every finite CDF value is zero
    // even when the term cap would otherwise refuse the sum.
    if (p.n == 0) {
        *out = Rational(0);
        return true;
    }
    if (failures > 512) return false;
    try {
        Rational sum(0);
        for (int i = 0; i <= failures; ++i) {
            Rational term;
            if (!infinit::probability::negativeBinomialPmf(i, successes, p,
                                                           &term)) {
                return false;
            }
            sum = sum + term;
        }
        *out = sum;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool exactHypergeometricCdf(int population, int successes, int draws,
                            int observed, Rational* out) {
    const int low = std::max(0, draws - (population - successes));
    const int high = std::min(successes, draws);
    if (observed < low) {
        *out = Rational(0);
        return true;
    }
    const int upper = std::min(observed, high);
    if (upper - low > 512) return false;
    try {
        Rational sum(0);
        for (int i = low; i <= upper; ++i) {
            Rational term;
            if (!infinit::probability::hypergeometricPmf(population, successes,
                                                         draws, i, &term)) {
                return false;
            }
            sum = sum + term;
        }
        *out = sum;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

/// Shared scaffolding for an exact PMF/CDF answer.
Result exactDistribution(Result& r, const std::string& label,
                         const Rational& value) {
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.exact_rational_arithmetic");
    answerExact(r, value, label + " = " + toLatex(Num(value)));
    addCheck(r, "check.probability_is_valid",
             !(value < Rational(0)) && !(Rational(1) < value));
    return r;
}

Result binomialTopic(const TopicRequest& req) {
    Result r = baseResult("prob_binomial");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 10, &n) || !intParam(req, "k", 5, &k)) {
        return codedFailure("bad_arguments");
    }
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n || n > 1000000) {
        return codedFailure("bad_arguments");
    }
    const bool cdf = req.text("kind", "pmf") == "cdf";
    Rational value;
    // Exact rationals stop fitting long before n does; above 200 trials the
    // numeric path is the only meaningful one, and it is evaluated in log
    // space so n = 10^6 still answers.
    const bool exact =
        n <= 200 &&
        (cdf ? infinit::probability::binomialCdf(
                   static_cast<int>(n), static_cast<int>(k), p, &value)
             : infinit::probability::binomialPmf(
                   static_cast<int>(n), static_cast<int>(k), p, &value));
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(k) + ")";
    if (!exact) {
        const double pd = p.toDouble();
        if (!(pd >= 0.0 && pd <= 1.0)) return codedFailure("bad_arguments");
        const double numeric =
            cdf ? infinit::probability::binomialCdfNumeric(
                      static_cast<int>(n), static_cast<int>(k), pd)
                : binomialPmfNumeric(static_cast<int>(n), static_cast<int>(k),
                                     pd);
        return numericDistribution(r, label, numeric);
    }
    return exactDistribution(r, label, value);
}

Result geometricTopic(const TopicRequest& req) {
    Result r = baseResult("prob_geometric");
    long long k = 0;
    if (!intParam(req, "k", 5, &k)) return codedFailure("bad_arguments");
    Rational p;
    if (!parseRationalToken(req.text("p", "1/3"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (k < 1 || k > 200000) return codedFailure("bad_arguments");
    const bool cdf = req.text("kind", "pmf") == "cdf";
    Rational value;
    const bool ok = cdf ? infinit::probability::geometricCdf(static_cast<int>(k), p, &value)
                        : infinit::probability::geometricPmf(static_cast<int>(k), p, &value);
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(k) + ")";
    if (!ok) {
        const double pd = p.toDouble();
        if (pd <= 0.0 || pd > 1.0) return codedFailure("bad_arguments");
        return numericDistribution(
            r, label,
            cdf ? geometricCdfNumeric(static_cast<int>(k), pd)
                : geometricPmfNumeric(static_cast<int>(k), pd));
    }
    return exactDistribution(r, label, value);
}

Result negativeBinomialTopic(const TopicRequest& req) {
    Result r = baseResult("prob_negbinom");
    long long failures = 0, successes = 0;
    if (!intParam(req, "failures", 4, &failures) ||
        !intParam(req, "successes", 2, &successes)) {
        return codedFailure("bad_arguments");
    }
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (failures < 0 || successes < 1 || failures > 200000 ||
        successes > 1000000) {
        return codedFailure("bad_arguments");
    }
    Rational value;
    const bool cdf = req.text("kind", "pmf") == "cdf";
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(failures) + ")";
    const double pd = p.toDouble();
    if (!(pd >= 0.0 && pd <= 1.0)) return codedFailure("bad_arguments");
    if (cdf) {
        // The CDF is a finite sum of rational PMF terms, so it stays exact
        // while the denominator fits; only a long or overflowing tail falls
        // back to the incomplete beta.
        if (exactNegativeBinomialCdf(static_cast<int>(failures),
                                     static_cast<int>(successes), p, &value)) {
            return exactDistribution(r, label, value);
        }
        if (pd <= 0.0) return codedFailure("bad_arguments");
        return numericDistribution(
            r, label,
            infinit::probability::negativeBinomialCdfNumeric(
                static_cast<int>(failures), static_cast<int>(successes), pd));
    }
    if (!infinit::probability::negativeBinomialPmf(
            static_cast<int>(failures), static_cast<int>(successes), p, &value)) {
        if (pd <= 0.0) return codedFailure("bad_arguments");
        return numericDistribution(
            r, label,
            negativeBinomialPmfNumeric(static_cast<int>(failures),
                                       static_cast<int>(successes), pd));
    }
    return exactDistribution(r, label, value);
}

Result hypergeometricTopic(const TopicRequest& req) {
    Result r = baseResult("prob_hypergeometric");
    long long population = 0, successes = 0, draws = 0, k = 0;
    if (!intParam(req, "population", 50, &population) ||
        !intParam(req, "successes", 10, &successes) ||
        !intParam(req, "draws", 5, &draws) || !intParam(req, "k", 2, &k)) {
        return codedFailure("bad_arguments");
    }
    if (population < 0 || successes < 0 || draws < 0 || k < 0 ||
        successes > population || draws > population || k > draws ||
        k > successes) {
        return codedFailure("bad_arguments");
    }
    // Counts beyond this leave both the exact coefficients and the int-based
    // numeric fallback meaningless, so they are refused up front.
    if (population > 1000000) return codedFailure("number_too_large");
    Rational value;
    const bool cdf = req.text("kind", "pmf") == "cdf";
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(k) + ")";
    if (cdf) {
        // The support is finite, so the CDF is an exact rational sum until its
        // denominator overflows; the log-space recurrence covers the rest.
        if (exactHypergeometricCdf(static_cast<int>(population),
                                   static_cast<int>(successes),
                                   static_cast<int>(draws), static_cast<int>(k),
                                   &value)) {
            return exactDistribution(r, label, value);
        }
        return numericDistribution(
            r, label,
            infinit::probability::hypergeometricCdfNumeric(
                static_cast<int>(population), static_cast<int>(successes),
                static_cast<int>(draws), static_cast<int>(k)));
    }
    if (!infinit::probability::hypergeometricPmf(
            static_cast<int>(population), static_cast<int>(successes),
            static_cast<int>(draws), static_cast<int>(k), &value)) {
        return numericDistribution(
            r, label,
            hypergeometricPmfNumeric(static_cast<int>(population),
                                     static_cast<int>(successes),
                                     static_cast<int>(draws),
                                     static_cast<int>(k)));
    }
    return exactDistribution(r, label, value);
}

Result poissonTopic(const TopicRequest& req) {
    Result r = baseResult("prob_poisson");
    long long k = 0;
    if (!intParam(req, "k", 3, &k)) return codedFailure("bad_arguments");
    const double lambda = req.number("lambda", 2.5);
    if (k < 0 || k > 1000000 || !(lambda > 0.0) || !std::isfinite(lambda)) {
        return codedFailure("bad_arguments");
    }
    const bool cdf = req.text("kind", "pmf") == "cdf";
    const double value = cdf
                             ? infinit::probability::poissonCdf(static_cast<int>(k), lambda)
                             : infinit::probability::poissonPmf(static_cast<int>(k), lambda);
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    addStep(r, "step.title.apply_the_formula",
            Sym("P(X = k) = exp(-lambda) lambda^k / k!"),
            "step.note.no_elementary_closed_form");
    answerNumeric(r, value, std::string(cdf ? "P(X \\le " : "P(X = ") +
                                 std::to_string(k) + ") \\approx " +
                                 formatNumber(value, 10, 0.0));
    addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    return r;
}

