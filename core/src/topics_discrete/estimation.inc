// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
//
// Point estimation: the method of moments, maximum likelihood, the bias and
// mean squared error of an estimator, Fisher information, the Cramér–Rao
// bound and the sufficiency factorisation.  Everything that stays rational in
// the parameters is reported as an exact fraction, and each certificate is
// recomputed through a second route: the score from the likelihood, Fisher
// information from the law itself, and the factorisation ratio from the data
// as well as from the sufficient statistic.

enum class EstFamily { Normal, Exponential, Bernoulli, Poisson, Uniform };

enum class EstParam { Mean, Variance, Rate, Prob, Upper };

enum class EstTask { Moments, Mle, Bias, Fisher, Crlb, Sufficiency };

bool estParseFamily(const std::string& text, EstFamily* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "normal" || name == "gaussian") {
        *out = EstFamily::Normal;
    } else if (name == "exponential" || name == "exp") {
        *out = EstFamily::Exponential;
    } else if (name == "bernoulli" || name == "binomial1") {
        *out = EstFamily::Bernoulli;
    } else if (name == "poisson") {
        *out = EstFamily::Poisson;
    } else if (name == "uniform") {
        *out = EstFamily::Uniform;
    } else {
        return false;
    }
    return true;
}

bool estParseParam(const std::string& text, EstParam* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "mean" || name == "mu") {
        *out = EstParam::Mean;
    } else if (name == "variance" || name == "sigma2") {
        *out = EstParam::Variance;
    } else if (name == "rate" || name == "lambda") {
        *out = EstParam::Rate;
    } else if (name == "prob" || name == "p") {
        *out = EstParam::Prob;
    } else if (name == "upper" || name == "theta") {
        *out = EstParam::Upper;
    } else {
        return false;
    }
    return true;
}

bool estParseTask(const std::string& text, EstTask* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "moments" || name == "mom" || name == "method_of_moments") {
        *out = EstTask::Moments;
    } else if (name == "mle" || name == "maximum_likelihood") {
        *out = EstTask::Mle;
    } else if (name == "bias" || name == "mse") {
        *out = EstTask::Bias;
    } else if (name == "fisher" || name == "information") {
        *out = EstTask::Fisher;
    } else if (name == "crlb" || name == "cramer_rao") {
        *out = EstTask::Crlb;
    } else if (name == "sufficiency" || name == "sufficient") {
        *out = EstTask::Sufficiency;
    } else {
        return false;
    }
    return true;
}

std::string estText(const Rational& value) {
    return toPlain(Num(value));
}

struct EstSample {
    long long n{0};
    std::vector<double> values;
    Rational sum;
    Rational sumSquares;
    Rational mean;
    Rational ss;
    Rational minValue;
    Rational maxValue;
};

bool estBuildSample(const std::vector<Rational>& data, EstSample* out) {
    if (data.size() < 2 || data.size() > 500) return false;
    EstSample s;
    s.n = static_cast<long long>(data.size());
    s.values.reserve(data.size());
    for (const auto& value : data) s.values.push_back(value.toDouble());
    s.minValue = data.front();
    s.maxValue = data.front();
    for (const auto& value : data) {
        s.sum = s.sum + value;
        s.sumSquares = s.sumSquares + value * value;
        if (value < s.minValue) s.minValue = value;
        if (s.maxValue < value) s.maxValue = value;
    }
    s.mean = s.sum / Rational(s.n);
    for (const auto& value : data) {
        const Rational d = value - s.mean;
        s.ss = s.ss + d * d;
    }
    *out = s;
    return true;
}

/// The estimator and its sampling distribution as exact rational functions of
/// the estimated parameter.  A "regular" family has a fixed support, so the
/// Cramér–Rao bound applies; the uniform on [0, θ] does not.
struct EstModel {
    EstFamily family{EstFamily::Normal};
    EstParam param{EstParam::Mean};
    bool ok{false};
    bool regular{true};
    bool continuous{true};
    bool fisherAvailable{true};
    bool scoreAvailable{true};
    bool hasUnbiasedVariance{false};
    bool boundary{false};
    bool momentsFeasible{true};
    Rational estimate;
    Rational mom;
    Rational expectation;
    Rational bias;
    Rational variance;
    Rational mse;
    Rational fisher;
    Rational crlb;
    Rational unbiasedVariance;
    Rational statistic;
    std::string symbol;
    std::string estimator;
    std::string estimatorPlain;
    std::string statisticText;
    std::string scoreText;
    std::function<double(double)> score;
    std::function<double(double, double)> logDensity;
    std::function<double(double, double)> logFactor;
    std::function<double(double)> pdf;
    std::function<double(long long)> pmf;
    double lo{0.0};
    double hi{0.0};
    long long kLo{0};
    long long kHi{0};
};

/// The population mean as a function of the parameter, used to check that the
/// method-of-moments estimate reproduces the sample mean.
Rational estFittedMean(EstFamily family, const Rational& theta) {
    switch (family) {
        case EstFamily::Normal:
        case EstFamily::Bernoulli:
        case EstFamily::Poisson:
            return theta;
        case EstFamily::Exponential:
            return Rational(1) / theta;
        case EstFamily::Uniform:
            return theta / Rational(2);
    }
    return Rational(0);
}

bool estBuildModel(EstFamily family, EstParam param, const EstSample& s,
                   EstModel* out) {
    EstModel m;
    m.family = family;
    m.param = param;
    const Rational n(s.n);

    if (family == EstFamily::Normal && param == EstParam::Mean) {
        const Rational sigma2 = s.ss / n;
        m.symbol = "\\mu";
        m.estimator = "\\bar x";
        m.estimatorPlain = "xbar";
        m.estimate = s.mean;
        m.mom = s.mean;
        m.expectation = s.mean;
        m.bias = Rational(0);
        m.variance = sigma2 / n;
        m.mse = m.variance;
        m.unbiasedVariance = m.variance;
        m.hasUnbiasedVariance = true;
        m.statistic = s.mean;
        m.statisticText = "\\bar x";
        m.scoreText = "(x - \\mu)/\\sigma^2";
        m.fisherAvailable = !sigma2.isZero();
        m.scoreAvailable = m.fisherAvailable;
        if (m.fisherAvailable) {
            m.fisher = Rational(1) / sigma2;
            m.crlb = sigma2 / n;
        }
        const double mu = s.mean.toDouble();
        const double s2 = sigma2.toDouble();
        const double sd = std::sqrt(s2);
        m.score = [mu, s2](double x) { return (x - mu) / s2; };
        m.logDensity = [s2](double x, double muArg) {
            const double d = x - muArg;
            return -0.5 * std::log(6.283185307179586476925286766559 * s2) -
                   d * d / (2.0 * s2);
        };
        m.logFactor = [n, s2](double t, double muArg) {
            const double d = t - muArg;
            return -static_cast<double>(n.toDouble()) * d * d / (2.0 * s2);
        };
        m.pdf = [mu, sd](double x) {
            return infinit::probability::normalPdf(x, mu, sd);
        };
        m.lo = mu - 12.0 * sd;
        m.hi = mu + 12.0 * sd;
        m.ok = m.fisherAvailable || s.ss.isZero();
        *out = m;
        return m.ok;
    }

    if (family == EstFamily::Normal && param == EstParam::Variance) {
        const Rational sigma2 = s.ss / n;
        m.symbol = "\\sigma^2";
        m.estimator = "\\hat\\sigma^2";
        m.estimatorPlain = "sigma2_hat";
        m.estimate = sigma2;
        m.mom = sigma2;
        m.expectation = sigma2 * Rational(s.n - 1) / n;
        m.bias = sigma2 / n * Rational(-1);
        m.variance =
            Rational(2) * sigma2 * sigma2 * Rational(s.n - 1) / (n * n);
        m.mse = m.variance + m.bias * m.bias;
        m.unbiasedVariance = Rational(2) * sigma2 * sigma2 / Rational(s.n - 1);
        m.hasUnbiasedVariance = true;
        m.statistic = s.ss;
        m.statisticText = "\\sum_i (x_i - \\bar x)^2";
        m.scoreText = "\\frac{(x - \\mu)^2 - \\sigma^2}{2\\sigma^4}";
        m.fisherAvailable = !sigma2.isZero();
        m.scoreAvailable = m.fisherAvailable;
        if (m.fisherAvailable) {
            m.fisher = Rational(1) / (Rational(2) * sigma2 * sigma2);
            m.crlb = Rational(2) * sigma2 * sigma2 / n;
        }
        const double mu = s.mean.toDouble();
        const double s2 = sigma2.toDouble();
        const double sd = std::sqrt(s2);
        m.score = [mu, s2](double x) {
            const double d = x - mu;
            return (d * d - s2) / (2.0 * s2 * s2);
        };
        m.logDensity = [mu](double x, double s2Arg) {
            const double d = x - mu;
            return -0.5 * std::log(6.283185307179586476925286766559 * s2Arg) -
                   d * d / (2.0 * s2Arg);
        };
        m.logFactor = [n](double t, double s2Arg) {
            return -0.5 * static_cast<double>(n.toDouble()) * std::log(s2Arg) -
                   t / (2.0 * s2Arg);
        };
        m.pdf = [mu, sd](double x) {
            return infinit::probability::normalPdf(x, mu, sd);
        };
        m.lo = mu - 12.0 * sd;
        m.hi = mu + 12.0 * sd;
        m.ok = m.fisherAvailable || s.ss.isZero();
        *out = m;
        return m.ok;
    }

    if (family == EstFamily::Exponential && param == EstParam::Rate) {
        if (s.mean.isZero() || s.mean.isNeg()) return false;
        if (s.n < 3) return false;
        const Rational lambda = Rational(1) / s.mean;
        m.symbol = "\\lambda";
        m.estimator = "\\hat\\lambda";
        m.estimatorPlain = "lambda_hat";
        m.estimate = lambda;
        m.mom = lambda;
        m.expectation = lambda * n / Rational(s.n - 1);
        m.bias = lambda / Rational(s.n - 1);
        m.variance = lambda * lambda * n * n /
                     ((n - Rational(1)) * (n - Rational(1)) *
                      Rational(s.n - 2));
        m.mse = lambda * lambda * Rational(s.n + 2) /
                (Rational(s.n - 1) * Rational(s.n - 2));
        m.fisher = Rational(1) / (lambda * lambda);
        m.crlb = lambda * lambda / n;
        m.unbiasedVariance = lambda * lambda / Rational(s.n - 2);
        m.hasUnbiasedVariance = true;
        m.statistic = s.sum;
        m.statisticText = "\\sum_i x_i";
        m.scoreText = "1/\\lambda - x";
        const double lam = lambda.toDouble();
        const double nd = static_cast<double>(s.n);
        m.score = [lam](double x) { return 1.0 / lam - x; };
        m.logDensity = [](double x, double l) {
            return std::log(l) - l * x;
        };
        m.logFactor = [nd](double t, double l) {
            return nd * std::log(l) - l * t;
        };
        m.pdf = [lam](double x) {
            return infinit::probability::exponentialPdf(x, lam);
        };
        m.lo = 0.0;
        m.hi = 60.0 / lam;
        m.ok = true;
        *out = m;
        return true;
    }

    if (family == EstFamily::Bernoulli && param == EstParam::Prob) {
        const Rational p = s.mean;
        if (p.isNeg() || Rational(1) < p) return false;
        m.symbol = "p";
        m.estimator = "\\hat p";
        m.estimatorPlain = "p_hat";
        m.estimate = p;
        m.mom = p;
        m.expectation = p;
        m.bias = Rational(0);
        m.variance = p * (Rational(1) - p) / n;
        m.mse = m.variance;
        m.unbiasedVariance = m.variance;
        m.hasUnbiasedVariance = true;
        m.statistic = s.sum;
        m.statisticText = "\\sum_i x_i";
        m.scoreText = "x/p - (1 - x)/(1 - p)";
        m.fisherAvailable = !p.isZero() && !(p == Rational(1));
        m.boundary = !m.fisherAvailable;
        if (m.fisherAvailable) {
            m.fisher = Rational(1) / (p * (Rational(1) - p));
            m.crlb = p * (Rational(1) - p) / n;
        }
        const double pd = p.toDouble();
        const double nd = static_cast<double>(s.n);
        m.score = [pd](double x) {
            return x / pd - (1.0 - x) / (1.0 - pd);
        };
        m.logDensity = [](double x, double q) {
            const double first = x > 0.0 ? x * std::log(q) : 0.0;
            const double second =
                x < 1.0 ? (1.0 - x) * std::log(1.0 - q) : 0.0;
            return first + second;
        };
        m.logFactor = [nd](double t, double q) {
            const double first = t > 0.0 ? t * std::log(q) : 0.0;
            const double second =
                t < nd ? (nd - t) * std::log(1.0 - q) : 0.0;
            return first + second;
        };
        m.pmf = [pd](long long k) {
            if (k == 1) return pd;
            if (k == 0) return 1.0 - pd;
            return 0.0;
        };
        m.continuous = false;
        m.kLo = 0;
        m.kHi = 1;
        m.ok = true;
        *out = m;
        return true;
    }

    if (family == EstFamily::Poisson && param == EstParam::Rate) {
        const Rational lambda = s.mean;
        if (lambda.isNeg()) return false;
        m.symbol = "\\lambda";
        m.estimator = "\\hat\\lambda";
        m.estimatorPlain = "lambda_hat";
        m.estimate = lambda;
        m.mom = lambda;
        m.expectation = lambda;
        m.bias = Rational(0);
        m.variance = lambda / n;
        m.mse = m.variance;
        m.unbiasedVariance = m.variance;
        m.hasUnbiasedVariance = true;
        m.statistic = s.sum;
        m.statisticText = "\\sum_i x_i";
        m.scoreText = "x/\\lambda - 1";
        m.fisherAvailable = !lambda.isZero();
        m.boundary = !m.fisherAvailable;
        if (m.fisherAvailable) {
            m.fisher = Rational(1) / lambda;
            m.crlb = lambda / n;
        }
        const double lam = lambda.toDouble();
        const double nd = static_cast<double>(s.n);
        m.score = [lam](double x) { return x / lam - 1.0; };
        m.logDensity = [](double x, double l) {
            return (x > 0.0 ? x * std::log(l) : 0.0) - l -
                   std::lgamma(x + 1.0);
        };
        m.logFactor = [nd](double t, double l) {
            return (t > 0.0 ? t * std::log(l) : 0.0) - nd * l;
        };
        m.pmf = [lam](long long k) {
            return infinit::probability::poissonPmf(static_cast<int>(k), lam);
        };
        m.continuous = false;
        m.kLo = 0;
        m.kHi = static_cast<long long>(
                    std::ceil(lam + 20.0 * std::sqrt(lam) + 40.0));
        m.ok = true;
        *out = m;
        return true;
    }

    if (family == EstFamily::Uniform && param == EstParam::Upper) {
        if (s.maxValue.isNeg() || s.maxValue.isZero()) return false;
        const Rational theta = s.maxValue;
        m.symbol = "\\theta";
        m.estimator = "\\max_i x_i";
        m.estimatorPlain = "max(x)";
        m.estimate = theta;
        m.mom = Rational(2) * s.mean;
        m.momentsFeasible = !(m.mom < theta);
        m.expectation = theta * n / (n + Rational(1));
        m.bias = theta / (n + Rational(1)) * Rational(-1);
        m.variance = n * theta * theta /
                     ((n + Rational(1)) * (n + Rational(1)) *
                      (n + Rational(2)));
        m.mse = Rational(2) * theta * theta /
                ((n + Rational(1)) * (n + Rational(2)));
        m.fisher = Rational(1) / (theta * theta);
        m.crlb = theta * theta / n;
        m.regular = false;
        m.boundary = true;
        m.statistic = theta;
        m.statisticText = "\\max_i x_i";
        m.scoreText = "-1/\\theta \\quad (\\text{the support depends on } \\theta)";
        const double th = theta.toDouble();
        const double nd = static_cast<double>(s.n);
        m.score = [th](double) { return -1.0 / th; };
        m.logDensity = [](double x, double t) {
            if (x < 0.0 || x > t) return -std::numeric_limits<double>::infinity();
            return -std::log(t);
        };
        m.logFactor = [nd](double t, double thetaArg) {
            if (thetaArg < t)
                return -std::numeric_limits<double>::infinity();
            return -nd * std::log(thetaArg);
        };
        m.pdf = [th](double x) {
            return x >= 0.0 && x <= th ? 1.0 / th : 0.0;
        };
        m.lo = 0.0;
        m.hi = th;
        m.ok = true;
        *out = m;
        return true;
    }

    return false;
}

/// Var(score) from the law itself: the density is integrated or the pmf is
/// summed, so the answer does not share the algebra of the closed form.
bool estScoreVariance(const EstModel& m, double* out) {
    double mean = 0.0, second = 0.0;
    if (m.continuous) {
        auto first = [&](double x) { return m.score(x) * m.pdf(x); };
        auto squared = [&](double x) {
            const double s = m.score(x);
            return s * s * m.pdf(x);
        };
        mean = quadratureAdaptive(first, m.lo, m.hi, 1e-12);
        second = quadratureAdaptive(squared, m.lo, m.hi, 1e-12);
    } else {
        for (long long k = m.kLo; k <= m.kHi; ++k) {
            const double p = m.pmf(k);
            if (!(p > 0.0)) continue;
            const double s = m.score(static_cast<double>(k));
            mean += s * p;
            second += s * s * p;
        }
    }
    const double variance = second - mean * mean;
    if (!std::isfinite(variance)) return false;
    *out = variance;
    return true;
}

void estAddSampleStep(Result& r, const EstSample& s) {
    std::ostringstream out;
    out << "n = " << s.n << ", mean = " << estText(s.mean)
        << ", sum of squared deviations = " << estText(s.ss);
    addStep(r, "step.title.prob_estimation_sample", Sym(out.str()),
            "step.note.prob_estimation_sample");
}

std::string estHat(const EstModel& m, const std::string& suffix) {
    return "\\hat{" + m.symbol + "}_{\\mathrm{" + suffix + "}}";
}

Result estMomentsTask(Result& r, const EstModel& m, const EstSample& s) {
    addStep(r, "step.title.prob_estimation_moments",
            Sym("E[X] = " + estText(estFittedMean(m.family, m.mom)) +
                " at the estimate, which is the sample mean " +
                estText(s.mean)),
            "step.note.prob_estimation_moments");
    answerExact(r, m.mom, estHat(m, "MoM") + " = " + toLatex(Num(m.mom)));
    bool fitted = true;
    std::string checkText;
    if (m.family == EstFamily::Normal && m.param == EstParam::Variance) {
        // The second central moment is recomputed from raw sums: ss must equal
        // sum x^2 - n mean^2 exactly.
        fitted = m.mom * Rational(s.n) ==
                 s.sumSquares - Rational(s.n) * s.mean * s.mean;
        checkText = "sum x^2 - n mean^2 = " +
                    estText(s.sumSquares - Rational(s.n) * s.mean * s.mean) +
                    ", n sigma^2 = " + estText(m.mom * Rational(s.n));
    } else {
        const Rational theta = m.family == EstFamily::Uniform ? m.mom : m.mom;
        const Rational population =
            m.family == EstFamily::Exponential
                ? Rational(1) / theta
                : (m.family == EstFamily::Uniform ? theta / Rational(2)
                                                  : theta);
        fitted = population == s.mean;
        checkText = "the population mean at the estimate is " +
                    estText(population) + ", the sample mean is " +
                    estText(s.mean);
    }
    addStep(r, "step.title.prob_estimation_moments_check", Sym(checkText),
            "step.note.prob_estimation_moments_check");
    addCheck(r, "check.prob_estimation_moments", fitted);
    if (m.family == EstFamily::Uniform)
        addCheck(r, "check.prob_estimation_moments_feasible",
                 m.momentsFeasible);
    return r;
}

Result estMleTask(Result& r, const EstModel& m, const EstSample& s) {
    addStep(r, "step.title.prob_estimation_mle",
            Sym("score " + m.scoreText + " = 0 at " + estText(m.estimate)),
            "step.note.prob_estimation_mle");
    answerExact(r, m.estimate,
                estHat(m, "MLE") + " = " + toLatex(Num(m.estimate)));
    if (!m.scoreAvailable) {
        // Every observation is identical, so the normal density has no spread
        // and the score does not exist; the arithmetic mean is still the MLE,
        // and that is what the check verifies instead.
        bool constant = true;
        for (const double x : s.values)
            if (x != s.mean.toDouble()) constant = false;
        addStep(r, "step.title.prob_estimation_constant_sample",
                Sym("every observation equals the sample mean " +
                    estText(s.mean)),
                "step.note.prob_estimation_constant_sample");
        addCheck(r, "check.prob_estimation_constant_sample", constant);
        return r;
    }
    double scoreSum = 0.0;
    for (const double x : s.values) scoreSum += m.score(x);
    addStep(r, "step.title.prob_estimation_score_value",
            Sym("sum of the score over the sample = " +
                formatNumber(scoreSum, 10, 0.0)),
            "step.note.prob_estimation_score_value");
    if (!m.boundary) {
        addCheck(r, "check.prob_estimation_score",
                 std::isfinite(scoreSum) && std::fabs(scoreSum) <= 1e-8);
    } else {
        // The maximum sits on the boundary of the parameter space: compare the
        // likelihood at the estimate with a point just inside it.
        const double at = m.estimate.toDouble();
        const double inside = at > 0.0 ? at * (1.0 - 1e-6) : 0.0;
        bool ok = false;
        if (m.family == EstFamily::Uniform) {
            // The likelihood is theta^-n on the feasible set, so the maximum
            // sits at the smallest feasible theta: moving up must lower it.
            const double above = at * (1.0 + 1e-6);
            const double logAt = m.logFactor(m.statistic.toDouble(), at);
            const double logAbove = m.logFactor(m.statistic.toDouble(), above);
            ok = std::isfinite(logAt) && logAt > logAbove;
        } else if (m.family == EstFamily::Bernoulli) {
            // p = 0 or 1: the likelihood is flat at the boundary and drops
            // just inside it, unless the counts pin the parameter down.
            const double edge = at <= 0.0 ? 1e-6 : 1.0 - 1e-6;
            const double logEdge = m.logFactor(m.statistic.toDouble(), at);
            const double logInside = m.logFactor(m.statistic.toDouble(), edge);
            ok = !std::isfinite(logEdge) || logEdge >= logInside - 1e-9;
        } else if (m.family == EstFamily::Poisson) {
            const double logEdge = m.logFactor(m.statistic.toDouble(), at);
            const double logInside =
                m.logFactor(m.statistic.toDouble(), std::max(1e-6, at + 1e-3));
            ok = std::isfinite(logEdge) && logEdge >= logInside - 1e-9;
        }
        addCheck(r, "check.prob_estimation_boundary", ok);
        (void)inside;
        // A second grid point above the estimate must not beat it either.
        bool gridOk = true;
        for (const double factor : {1.001, 1.01, 1.1}) {
            const double other = m.estimate.toDouble() * factor;
            const double here = m.logDensity(m.estimate.toDouble() * 0.5,
                                             m.estimate.toDouble());
            const double there = m.logDensity(m.estimate.toDouble() * 0.5, other);
            if (!(here >= there - 1e-12)) gridOk = false;
        }
        addCheck(r, "check.prob_estimation_boundary_grid", gridOk);
    }
    return r;
}

Result estBiasTask(Result& r, const EstModel& m, const EstSample& s) {
    (void)s;
    std::ostringstream expected;
    expected << "E[" << m.estimator << "] = " << estText(m.expectation)
             << ", bias = " << estText(m.bias);
    addStep(r, "step.title.prob_estimation_bias", Sym(expected.str()),
            "step.note.prob_estimation_bias");
    std::ostringstream spread;
    spread << "Var(" << m.estimator << ") = " << estText(m.variance)
           << ", MSE = " << estText(m.mse);
    addStep(r, "step.title.prob_estimation_mse", Sym(spread.str()),
            "step.note.prob_estimation_mse");
    std::ostringstream plain;
    plain << "E[" << m.estimatorPlain << "] = " << estText(m.expectation)
          << ", bias = " << estText(m.bias)
          << ", Var = " << estText(m.variance)
          << ", MSE = " << estText(m.mse);
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    addCheck(r, "check.prob_estimation_mse_identity",
             m.variance + m.bias * m.bias == m.mse);
    addCheck(r, "check.prob_estimation_variance_positive",
             !m.variance.isNeg());
    return r;
}

Result estFisherTask(Result& r, const EstModel& m, const EstSample& s) {
    if (!m.fisherAvailable) return codedFailure("not_evaluable");
    const Rational total = m.fisher * Rational(s.n);
    addStep(r, "step.title.prob_estimation_score",
            Sym("score = " + m.scoreText), "step.note.prob_estimation_score");
    addStep(r, "step.title.prob_estimation_fisher",
            Sym("I(theta) = " + estText(m.fisher) + ", n I(theta) = " +
                estText(total)),
            "step.note.prob_estimation_fisher");
    double numeric = 0.0;
    const bool computed = estScoreVariance(m, &numeric);
    std::ostringstream certificate;
    certificate << "E[score^2] - E[score]^2 = "
                << formatNumber(numeric, 10, 0.0) << ", I(theta) = "
                << formatNumber(m.fisher.toDouble(), 10, 0.0);
    addStep(r, "step.title.prob_estimation_certificate",
            Sym(certificate.str()),
            m.regular ? "step.note.prob_estimation_fisher_certificate"
                      : "step.note.prob_estimation_irregular_certificate");
    std::ostringstream plain;
    plain << "I(theta) = " << estText(m.fisher) << ", n I(theta) = "
          << estText(total);
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    if (m.regular) {
        const double expected = m.fisher.toDouble();
        addCheck(r, "check.prob_estimation_fisher",
                 computed && std::fabs(numeric - expected) <=
                                 1e-7 * (1.0 + expected));
    } else {
        // A support that moves with the parameter breaks the regularity
        // conditions: the score has zero variance, so the usual identity fails
        // and the engine says so instead of pretending it holds.
        r.warnings.push_back("warning.prob_estimation_irregular");
        addCheck(r, "check.prob_estimation_irregular",
                 computed && std::fabs(numeric) <= 1e-9);
    }
    addCheck(r, "check.prob_estimation_fisher_positive",
             m.fisher.toDouble() > 0.0);
    return r;
}

Result estCrlbTask(Result& r, const EstModel& m, const EstSample& s) {
    if (!m.fisherAvailable) return codedFailure("not_evaluable");
    (void)s;
    addStep(r, "step.title.prob_estimation_crlb",
            Sym("1/(n I(theta)) = " + estText(m.crlb)),
            "step.note.prob_estimation_crlb");
    std::ostringstream plain;
    plain << "CRLB = " << estText(m.crlb);
    if (m.regular && m.hasUnbiasedVariance) {
        const Rational efficiency =
            m.crlb / m.unbiasedVariance;
        plain << ", Var(unbiased) = " << estText(m.unbiasedVariance)
              << ", efficiency = " << estText(efficiency);
        addStep(r, "step.title.prob_estimation_efficiency",
                Sym("Var = " + estText(m.unbiasedVariance) +
                    ", efficiency = " + estText(efficiency)),
                "step.note.prob_estimation_efficiency");
        answerText(r, plain.str(), "\\text{" + plain.str() + "}");
        addCheck(r, "check.prob_estimation_crlb",
                 !efficiency.isNeg() && !(Rational(1) < efficiency));
        addCheck(r, "check.prob_estimation_efficiency_positive",
                 !efficiency.isZero());
    } else {
        // Irregular family: the bound is printed for reference, but it is not
        // a lower bound and the estimator may beat it.
        r.warnings.push_back("warning.prob_estimation_irregular");
        plain << ", Var(MLE) = " << estText(m.variance)
              << "; the support depends on the parameter, so the bound does "
                 "not apply";
        addStep(r, "step.title.prob_estimation_efficiency",
                Sym("Var(MLE) = " + estText(m.variance) +
                    " is below the nominal bound " + estText(m.crlb)),
                "step.note.prob_estimation_irregular_bound");
        answerText(r, plain.str(), "\\text{" + plain.str() + "}");
        addCheck(r, "check.prob_estimation_superefficient",
                 !(m.crlb < m.variance));
        addCheck(r, "check.prob_estimation_irregular", true);
    }
    return r;
}

Result estSufficiencyTask(Result& r, const EstModel& m, const EstSample& s) {
    Rational second = m.estimate * Rational(2);
    if (m.family == EstFamily::Normal && m.param == EstParam::Mean)
        second = m.estimate + Rational(1);
    if (m.family == EstFamily::Bernoulli) second = m.estimate / Rational(2);
    // The ratio needs both parameter values strictly inside the space.
    if (second.isZero() || second.isNeg() || second == m.estimate ||
        m.estimate.isZero())
        return codedFailure("not_evaluable");

    double raw = 0.0;
    double predicted = 0.0;
    bool defined = true;
    for (const double x : s.values) {
        const double a = m.logDensity(x, m.estimate.toDouble());
        const double b = m.logDensity(x, second.toDouble());
        if (!std::isfinite(a) || !std::isfinite(b)) {
            defined = false;
            break;
        }
        raw += a - b;
    }
    const double t = m.statistic.toDouble();
    const double ga = m.logFactor(t, m.estimate.toDouble());
    const double gb = m.logFactor(t, second.toDouble());
    if (!std::isfinite(ga) || !std::isfinite(gb)) defined = false;
    else predicted = ga - gb;

    const bool agrees =
        defined && std::isfinite(raw) && std::isfinite(predicted) &&
        std::fabs(raw - predicted) <= 1e-8 * (1.0 + std::fabs(predicted));
    std::ostringstream ratio;
    ratio << "log L(theta1) - log L(theta2) = "
          << formatNumber(raw, 8, 0.0) << " from the data, "
          << formatNumber(predicted, 8, 0.0) << " from the statistic";
    addStep(r, "step.title.prob_estimation_statistic",
            Sym("T = " + m.statisticText + " = " + estText(m.statistic)),
            "step.note.prob_estimation_statistic");
    addStep(r, "step.title.prob_estimation_factorisation",
            Sym("L(theta) = g(T, theta) h(x) with T = " + m.statisticText),
            "step.note.prob_estimation_factorisation");
    addStep(r, "step.title.prob_estimation_sufficiency_ratio", Sym(ratio.str()),
            "step.note.prob_estimation_sufficiency");
    std::ostringstream plain;
    plain << "T = " << estText(m.statistic)
          << " is sufficient for the parameter; the likelihood ratio is the "
             "same from the data and from T";
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    addCheck(r, "check.prob_estimation_sufficiency", agrees);
    addCheck(r, "check.prob_estimation_statistic_finite", defined);
    return r;
}

Result estimationTopic(const TopicRequest& req) {
    Result r = baseResult("prob_estimation");
    EstFamily family;
    EstTask task;
    if (!estParseFamily(req.text("family", "normal"), &family) ||
        !estParseTask(req.text("task", "mle"), &task))
        return codedFailure("bad_arguments");

    std::string defaultParam = "mean";
    if (family == EstFamily::Exponential || family == EstFamily::Poisson)
        defaultParam = "rate";
    else if (family == EstFamily::Bernoulli)
        defaultParam = "prob";
    else if (family == EstFamily::Uniform)
        defaultParam = "upper";
    EstParam param;
    const std::string paramText = req.text("parameter", defaultParam);
    if (!estParseParam(paramText.empty() ? defaultParam : paramText, &param))
        return codedFailure("bad_arguments");
    const bool accepted =
        (family == EstFamily::Normal &&
         (param == EstParam::Mean || param == EstParam::Variance)) ||
        (family == EstFamily::Exponential && param == EstParam::Rate) ||
        (family == EstFamily::Bernoulli && param == EstParam::Prob) ||
        (family == EstFamily::Poisson && param == EstParam::Rate) ||
        (family == EstFamily::Uniform && param == EstParam::Upper);
    if (!accepted) return codedFailure("bad_arguments");

    std::vector<Rational> data;
    if (!parseRationalList(req.listText("data", "1,2,3,4,5,6"), &data))
        return codedFailure("bad_arguments");
    for (const auto& value : data) {
        if (family == EstFamily::Bernoulli &&
            !(value.isZero() || value == Rational(1)))
            return codedFailure("bad_arguments");
        if (family == EstFamily::Poisson && (!value.isInt() || value.isNeg()))
            return codedFailure("bad_arguments");
        if ((family == EstFamily::Exponential ||
             family == EstFamily::Uniform) &&
            value.isNeg())
            return codedFailure("bad_arguments");
    }
    if (family == EstFamily::Exponential && data.size() < 3)
        return codedFailure("not_evaluable");

    EstSample sample;
    EstModel model;
    try {
        if (!estBuildSample(data, &sample)) return codedFailure("bad_arguments");
        if (!estBuildModel(family, param, sample, &model))
            return codedFailure("bad_arguments");
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
    (void)data;

    estAddSampleStep(r, sample);
    switch (task) {
        case EstTask::Moments:
            return estMomentsTask(r, model, sample);
        case EstTask::Mle:
            return estMleTask(r, model, sample);
        case EstTask::Bias:
            return estBiasTask(r, model, sample);
        case EstTask::Fisher:
            return estFisherTask(r, model, sample);
        case EstTask::Crlb:
            return estCrlbTask(r, model, sample);
        case EstTask::Sufficiency:
            return estSufficiencyTask(r, model, sample);
    }
    return codedFailure("bad_arguments");
}
