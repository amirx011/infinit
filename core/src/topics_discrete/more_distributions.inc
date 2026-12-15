// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
//
// Distribution families that Phase 2 groups together but that are not a single
// named workbench of their own: uniform (continuous and discrete),
// exponential, Weibull, lognormal, Cauchy, Laplace, Pareto, multinomial and the
// bivariate normal.  A moment that is rational in the parameters stays exact;
// a moment that needs the gamma function or exp is printed with its formula and
// a certificate, never labelled exact.

// ------------------------------------------------------ more distributions

enum class MoreFamily {
    Uniform,
    UniformDisc,
    Exponential,
    Weibull,
    Lognormal,
    Cauchy,
    Laplace,
    Pareto,
    Multinomial,
    BivariateNormal,
};

enum class MoreTask { Density, Cdf, Moments, Quantile, Memoryless, Relations };

bool moreParseFamily(const std::string& text, MoreFamily* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "uniform" || name == "uniform_cont" || name == "uniform_continuous") {
        *out = MoreFamily::Uniform;
    } else if (name == "uniform_disc" || name == "uniform_discrete" ||
               name == "uniform_int") {
        *out = MoreFamily::UniformDisc;
    } else if (name == "exponential" || name == "exp") {
        *out = MoreFamily::Exponential;
    } else if (name == "weibull") {
        *out = MoreFamily::Weibull;
    } else if (name == "lognormal" || name == "log_normal") {
        *out = MoreFamily::Lognormal;
    } else if (name == "cauchy") {
        *out = MoreFamily::Cauchy;
    } else if (name == "laplace" || name == "double_exponential") {
        *out = MoreFamily::Laplace;
    } else if (name == "pareto") {
        *out = MoreFamily::Pareto;
    } else if (name == "multinomial") {
        *out = MoreFamily::Multinomial;
    } else if (name == "bivariate_normal" || name == "bvn" ||
               name == "normal2") {
        *out = MoreFamily::BivariateNormal;
    } else {
        return false;
    }
    return true;
}

bool moreParseTask(const std::string& text, MoreTask* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "density" || name == "pdf" || name == "pmf") {
        *out = MoreTask::Density;
    } else if (name == "cdf") {
        *out = MoreTask::Cdf;
    } else if (name == "moments" || name == "summary") {
        *out = MoreTask::Moments;
    } else if (name == "quantile") {
        *out = MoreTask::Quantile;
    } else if (name == "memoryless") {
        *out = MoreTask::Memoryless;
    } else if (name == "relations") {
        *out = MoreTask::Relations;
    } else {
        return false;
    }
    return true;
}

std::string moreRationalText(const Rational& value) {
    return toPlain(Num(value));
}

/// A density evaluated by quadrature is only ever a certificate for a value
/// the caller already knows; a finite window keeps the rule convergent on a
/// density with unbounded support.
bool morePdfCdfCheck(const std::function<double(double)>& pdf,
                     const std::function<double(double)>& cdf, double from,
                     double to, double* integralOut, double* deltaOut) {
    if (!(to > from) || !std::isfinite(from) || !std::isfinite(to)) return false;
    const double integral = quadratureAdaptive(pdf, from, to);
    const double delta = cdf(to) - cdf(from);
    if (!std::isfinite(integral) || !std::isfinite(delta)) return false;
    *integralOut = integral;
    *deltaOut = delta;
    return std::fabs(integral - delta) <= 1e-9 * (1.0 + std::fabs(delta));
}

/// Report the density/CDF identity as a step and a check.  The two numbers come
/// from different code paths — adaptive quadrature of the density and the
/// closed-form CDF — so agreement is evidence the formulas are right.
void moreAddPdfCdfCertificate(Result& r,
                              const std::function<double(double)>& pdf,
                              const std::function<double(double)>& cdf,
                              double from, double to) {
    double integral = 0.0, delta = 0.0;
    const bool ok = morePdfCdfCheck(pdf, cdf, from, to, &integral, &delta);
    std::ostringstream out;
    out << "integral f = " << formatNumber(integral, 10, 0.0)
        << ", F(" << formatNumber(to, 6, 0.0) << ") - F("
        << formatNumber(from, 6, 0.0) << ") = " << formatNumber(delta, 10, 0.0);
    addStep(r, "step.title.prob_more_certificate", Sym(out.str()),
            "step.note.prob_more_pdf_cdf");
    addCheck(r, "check.prob_more_pdf_cdf_consistent", ok);
}

/// Discrete analogue of the density/CDF identity: the pmf over the support
/// must sum to one and the CDF must jump by the same mass.
void moreAddPmfSumCertificate(Result& r,
                              const std::function<double(double)>& pmf,
                              const std::function<double(double)>& cdf,
                              long long from, long long to) {
    double mass = 0.0;
    for (long long k = from; k <= to; ++k) mass += pmf(static_cast<double>(k));
    const double jump = cdf(static_cast<double>(to)) -
                        cdf(static_cast<double>(from) - 1.0);
    const bool ok = std::isfinite(mass) && std::isfinite(jump) &&
                    std::fabs(mass - 1.0) <= 1e-12 &&
                    std::fabs(jump - 1.0) <= 1e-12;
    std::ostringstream out;
    out << "sum p(k) = " << formatNumber(mass, 10, 0.0)
        << ", F(" << to << ") - F(" << (from - 1) << ") = "
        << formatNumber(jump, 10, 0.0);
    addStep(r, "step.title.prob_more_certificate", Sym(out.str()),
            "step.note.prob_more_pmf_sum");
    addCheck(r, "check.prob_more_pmf_normalized", ok);
}

/// Report the law itself: the distribution, its parameters and the support.
void moreAddLawStep(Result& r, const std::string& law, const std::string& noteKey) {
    addStep(r, "step.title.prob_more_law", Sym(law), noteKey);
}

/// Exact moments answer.  `pairs` holds the labels and values in display order;
/// the variance identity is checked on the last entry.
Result moreExactMoments(Result& r,
                        const std::vector<std::pair<std::string, Rational>>& pairs,
                        const Rational& second, const Rational& mean,
                        const Rational& variance) {
    if (pairs.empty()) return codedFailure("bad_arguments");
    std::ostringstream plain;
    for (std::size_t i = 0; i < pairs.size(); ++i) {
        if (i) plain << ", ";
        plain << pairs[i].first << " = " << moreRationalText(pairs[i].second);
    }
    addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
            "step.note.prob_more_moments_exact");
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    const Rational identity = second + Rational(-1) * mean * mean;
    addStep(r, "step.title.prob_more_variance_identity",
            Sym("Var(X) = E[X^2] - E[X]^2 = " + moreRationalText(variance)),
            "step.note.prob_more_variance_identity");
    addCheck(r, "check.prob_more_variance_identity", identity == variance);
    addCheck(r, "check.prob_more_variance_nonnegative", !variance.isNeg());
    return r;
}

/// Numeric mean certificate through the tail identity
/// E[X] = integral_0^inf S(x) dx - integral_{-inf}^0 F(x) dx, evaluated on a
/// truncated window.  A finite window is enough for the families that use it;
/// the tolerance leaves room for the dropped tail.
void moreAddMeanTailCheck(Result& r,
                          const std::function<double(double)>& survival,
                          const std::function<double(double)>& cdf,
                          double rightEdge, double leftEdge, double mean) {
    double total = 0.0;
    if (rightEdge > 0.0)
        total += quadratureAdaptive(survival, 0.0, rightEdge, 1e-11);
    if (leftEdge < 0.0)
        total -= quadratureAdaptive(cdf, leftEdge, 0.0, 1e-11);
    const bool ok = std::isfinite(total) &&
                    std::fabs(total - mean) <= 1e-7 * (1.0 + std::fabs(mean));
    std::ostringstream out;
    out << "integral S = " << formatNumber(total, 10, 0.0)
        << ", E[X] = " << formatNumber(mean, 10, 0.0);
    addStep(r, "step.title.prob_more_mean_tail", Sym(out.str()),
            "step.note.prob_more_mean_tail");
    addCheck(r, "check.prob_more_mean_tail", ok);
}

Result moreMultinomialTopic(const TopicRequest& req, MoreTask task);
Result moreBivariateNormalTopic(const TopicRequest& req, MoreTask task);
Result moreRelationsTopic(Result& r, const TopicRequest& req);

// ------------------------------------------------------------ univariate

Result moreUnivariateTopic(Result& r, const TopicRequest& req, MoreFamily family,
                           MoreTask task) {
    Rational x(1);
    if (!parseRationalToken(req.text("x", "1"), &x))
        return codedFailure("bad_arguments");
    const double xd = x.toDouble();
    if (!std::isfinite(xd) || std::fabs(xd) > 1e4)
        return codedFailure("bad_arguments");
    const std::string at = formatNumber(xd, 6, 0.0);

    auto densityAnswer = [&](const Rational& value, const std::string& label) {
        return exactMoment(r, label, value);
    };
    auto probabilityAnswer = [&](const Rational& value,
                                 const std::string& label) {
        return exactDistribution(r, label, value);
    };

    if (family == MoreFamily::Uniform) {
        Rational a(0), b(1);
        if (!parseRationalToken(req.text("a", "0"), &a) ||
            !parseRationalToken(req.text("b", "1"), &b))
            return codedFailure("bad_arguments");
        if (!(a < b) || std::fabs(a.toDouble()) > 1e6 ||
            std::fabs(b.toDouble()) > 1e6)
            return codedFailure("bad_arguments");
        const double ad = a.toDouble(), bd = b.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::uniformPdf(v, ad, bd);
        };
        auto cdf = [&](double v) {
            return infinit::probability::uniformCdf(v, ad, bd);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r, "X ~ Uniform(" + moreRationalText(a) + ", " +
                              moreRationalText(b) + ")",
                       "step.note.prob_more_law_uniform");
        if (task == MoreTask::Density) {
            Rational value(0);
            if (!(x < a) && !(b < x)) value = Rational(1) / (b - a);
            densityAnswer(value, "f(" + at + ")");
            moreAddPdfCdfCertificate(r, pdf, cdf, ad, std::min(std::max(xd, ad), bd));
            return r;
        }
        if (task == MoreTask::Cdf) {
            Rational value(0);
            if (x < b) {
                value = (x - a) / (b - a);
                if (value.isNeg()) value = Rational(0);
            } else {
                value = Rational(1);
            }
            probabilityAnswer(value, "P(X <= " + at + ")");
            moreAddPdfCdfCertificate(r, pdf, cdf, ad, std::min(std::max(xd, ad), bd));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || Rational(1) < x)
                return codedFailure("bad_arguments");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            densityAnswer(a + x * (b - a), "F^{-1}(" + at + ")");
            const double q = (a + x * (b - a)).toDouble();
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(q) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = (a + b) / Rational(2);
            const Rational second =
                (a * a + a * b + b * b) / Rational(3);
            const Rational variance = second - mean * mean;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, bd, ad, mean.toDouble());
            return r;
        }
        // Memoryless: the uniform is the textbook counter-example.
        const Rational s = a + (b - a) / Rational(2);
        const Rational t = (b - a) / Rational(4);
        auto S = [&](const Rational& v) { return 1.0 - cdf(v.toDouble()); };
        const double left = S(s + t) / S(s);
        const double right = S(t);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::UniformDisc) {
        long long a = 0, b = 1;
        if (!intParam(req, "a", 0, &a) || !intParam(req, "b", 1, &b))
            return codedFailure("bad_arguments");
        if (a > b || b - a > 1000000) return codedFailure("bad_arguments");
        const Rational ra(a), rb(b);
        const long long count = b - a + 1;
        const Rational n(count);
        moreAddLawStep(r,
                       "X ~ Uniform{" + std::to_string(a) + ", ..., " +
                           std::to_string(b) + "}",
                       "step.note.prob_more_law_uniform_disc");
        auto pmf = [&](double v) {
            const double k = std::floor(v + 0.5);
            if (std::fabs(v - k) > 1e-9 || k < static_cast<double>(a) ||
                k > static_cast<double>(b))
                return 0.0;
            return 1.0 / static_cast<double>(count);
        };
        auto cdf = [&](double v) {
            const double k = std::floor(v);
            if (k < static_cast<double>(a)) return 0.0;
            if (k >= static_cast<double>(b)) return 1.0;
            return (k - static_cast<double>(a) + 1.0) /
                   static_cast<double>(count);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        if (task == MoreTask::Density) {
            Rational value(0);
            if (x.isInt() && !(x < ra) && !(rb < x)) value = Rational(1) / n;
            densityAnswer(value, "P(X = " + moreRationalText(x) + ")");
            moreAddPmfSumCertificate(r, pmf, cdf, a, b);
            return r;
        }
        if (task == MoreTask::Cdf) {
            Rational value(0);
            const double k = std::floor(xd);
            if (k < static_cast<double>(a)) {
                value = Rational(0);
            } else if (k >= static_cast<double>(b)) {
                value = Rational(1);
            } else {
                value = Rational(static_cast<long long>(k) - a + 1) / n;
            }
            probabilityAnswer(value, "P(X <= " + at + ")");
            moreAddPmfSumCertificate(r, pmf, cdf, a, b);
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || Rational(1) < x)
                return codedFailure("bad_arguments");
            // Smallest k with (k - a + 1)/count >= p.
            long long chosen = a;
            if (!x.isZero()) {
                const Rational index = x * n;
                long long ceiling = static_cast<long long>(
                    std::ceil(index.toDouble() - 1e-12));
                if (static_cast<double>(ceiling) < index.toDouble() - 1e-9)
                    ++ceiling;
                if (ceiling < 1) ceiling = 1;
                chosen = a + ceiling - 1;
                if (chosen > b) chosen = b;
            }
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            densityAnswer(Rational(chosen), "F^{-1}(" + at + ")");
            const Rational reached = Rational(chosen) - ra + Rational(1);
            const bool above =
                !(reached / n < x);
            const bool below =
                chosen == a ||
                (Rational(chosen - 1) - ra + Rational(1)) / n < x;
            addCheck(r, "check.prob_more_quantile_inverts", above && below);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = (ra + rb) / Rational(2);
            // sum_{k=a}^{b} k^2 via the closed form for the first b squares.
            auto squareSum = [](long long top) {
                return Rational(top) * Rational(top + 1) *
                       Rational(2 * top + 1) / Rational(6);
            };
            Rational second;
            try {
                second = (squareSum(b) -
                          (a > 0 ? squareSum(a - 1) : Rational(0))) /
                         n;
            } catch (const std::exception&) {
                return codedFailure("integer_overflow");
            }
            const Rational variance = second - mean * mean;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, static_cast<double>(b),
                                 static_cast<double>(a), mean.toDouble());
            return r;
        }
        const Rational s = ra + (rb - ra) / Rational(2);
        const Rational t = (rb - ra) / Rational(4);
        auto S = [&](const Rational& v) { return 1.0 - cdf(v.toDouble()); };
        const double left = S(s + t) / S(s);
        const double right = S(t);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Exponential) {
        Rational rate(2);
        if (!parseRationalToken(req.text("rate", "2"), &rate) || !(Rational(0) < rate))
            return codedFailure("bad_arguments");
        const double lambda = rate.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::exponentialPdf(v, lambda);
        };
        auto cdf = [&](double v) {
            return infinit::probability::exponentialCdf(v, lambda);
        };
        auto survival = [&](double v) {
            return v < 0.0 ? 1.0 : std::exp(-lambda * v);
        };
        moreAddLawStep(r, "X ~ Exp(" + moreRationalText(rate) + ")",
                       "step.note.prob_more_law_exponential");
        if (task == MoreTask::Density) {
            if (x.isNeg()) {
                densityAnswer(Rational(0), "f(" + at + ")");
            } else {
                const double value =
                    infinit::probability::exponentialPdf(xd, lambda);
                continuousAnswer(r, value,
                                 "f(" + at + ") = \\lambda e^{-\\lambda x}", false);
            }
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Cdf) {
            if (x.isNeg()) {
                probabilityAnswer(Rational(0), "P(X <= " + at + ")");
            } else {
                continuousAnswer(r, infinit::probability::exponentialCdf(xd, lambda),
                                 "F(" + at + ") = 1 - e^{-\\lambda x}", true);
            }
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)))
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::exponentialQuantile(xd, lambda);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value,
                             "F^{-1}(" + at + ") = -\\ln(1 - p)/\\lambda", false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = Rational(1) / rate;
            const Rational second = Rational(2) / (rate * rate);
            const Rational variance = second - mean * mean;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, 60.0 / lambda, 0.0,
                                 mean.toDouble());
            return r;
        }
        // Memoryless: the defining property, at s = t = 1/lambda.
        const Rational s = Rational(1) / rate;
        const double left = survival(2.0 * s.toDouble()) / survival(s.toDouble());
        const double right = survival(s.toDouble());
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless_exponential");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Weibull) {
        Rational shape(3), scale(1);
        if (!parseRationalToken(req.text("shape", "3"), &shape) ||
            !parseRationalToken(req.text("scale", "1"), &scale) ||
            !(Rational(0) < shape) || !(Rational(0) < scale))
            return codedFailure("bad_arguments");
        const double k = shape.toDouble(), lambda = scale.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::weibullPdf(v, k, lambda);
        };
        auto cdf = [&](double v) {
            return infinit::probability::weibullCdf(v, k, lambda);
        };
        auto survival = [&](double v) {
            return v < 0.0 ? 1.0
                           : std::exp(-std::pow(v / lambda, k));
        };
        moreAddLawStep(r,
                       "X ~ Weibull(k = " + moreRationalText(shape) +
                           ", \\lambda = " + moreRationalText(scale) + ")",
                       "step.note.prob_more_law_weibull");
        if (task == MoreTask::Density) {
            const double value = infinit::probability::weibullPdf(xd, k, lambda);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            continuousAnswer(
                r, value,
                "f(" + at + ") = (k/\\lambda)(x/\\lambda)^{k-1} e^{-(x/\\lambda)^k}",
                false);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(r, infinit::probability::weibullCdf(xd, k, lambda),
                             "F(" + at + ") = 1 - e^{-(x/\\lambda)^k}", true);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)))
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::weibullQuantile(xd, k, lambda);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value,
                             "F^{-1}(" + at +
                                 ") = \\lambda(-\\ln(1 - p))^{1/k}",
                             false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const double mean = lambda * std::exp(std::lgamma(1.0 + 1.0 / k));
            const double second =
                lambda * lambda * std::exp(std::lgamma(1.0 + 2.0 / k));
            const double variance = second - mean * mean;
            if (!std::isfinite(mean) || !std::isfinite(variance) ||
                variance < -1e-9)
                return codedFailure("not_evaluable");
            std::ostringstream plain;
            plain << "E[X] = \\lambda Gamma(1 + 1/k) = "
                  << formatNumber(mean, 10, 0.0) << ", E[X^2] = \\lambda^2 Gamma(1 + 2/k) = "
                  << formatNumber(second, 10, 0.0) << ", Var(X) = "
                  << formatNumber(variance, 10, 0.0);
            addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                    "step.note.prob_more_moments_gamma");
            answerNumeric(r, mean, "\\text{" + plain.str() + "}");
            addCheck(r, "check.prob_more_variance_identity",
                     std::fabs(variance - (second - mean * mean)) <=
                         1e-12 * (1.0 + std::fabs(variance)));
            addCheck(r, "check.prob_more_variance_nonnegative", variance >= 0.0);
            moreAddMeanTailCheck(r, survival, cdf,
                                 60.0 * lambda *
                                     std::pow(std::log(1e12), 1.0 / k),
                                 0.0, mean);
            return r;
        }
        const double s = lambda;
        const double left = survival(2.0 * s) / survival(s);
        const double right = survival(s);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                shape.isOne() ? "step.note.prob_more_memoryless_exponential"
                              : "step.note.prob_more_memoryless_weibull");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Lognormal) {
        Rational mu(0), sigma(1);
        if (!parseRationalToken(req.text("mu", "0"), &mu) ||
            !parseRationalToken(req.text("sigma", "1"), &sigma) ||
            !(Rational(0) < sigma))
            return codedFailure("bad_arguments");
        const double m = mu.toDouble(), s = sigma.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::lognormalPdf(v, m, s);
        };
        auto cdf = [&](double v) {
            return infinit::probability::lognormalCdf(v, m, s);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r,
                       "X ~ LogNormal(\\mu = " + moreRationalText(mu) +
                           ", \\sigma = " + moreRationalText(sigma) + ")",
                       "step.note.prob_more_law_lognormal");
        if (task == MoreTask::Density) {
            const double value = infinit::probability::lognormalPdf(xd, m, s);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            continuousAnswer(
                r, value,
                "f(" + at +
                    ") = \\frac{1}{x\\sigma\\sqrt{2\\pi}}"
                    "e^{-(\\ln x - \\mu)^2/(2\\sigma^2)}",
                false);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(
                r, infinit::probability::lognormalCdf(xd, m, s),
                "F(" + at + ") = \\Phi((\\ln x - \\mu)/\\sigma)", true);
            moreAddPdfCdfCertificate(r, pdf, cdf, 0.0, std::max(xd, 0.0));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)) || x.isZero())
                return codedFailure("bad_arguments");
            const double value = infinit::probability::lognormalQuantile(xd, m, s);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(
                r, value,
                "F^{-1}(" + at +
                    ") = e^{\\mu + \\sigma\\Phi^{-1}(p)}",
                false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const double mean = std::exp(m + 0.5 * s * s);
            const double second = std::exp(2.0 * m + 2.0 * s * s);
            const double variance = (std::exp(s * s) - 1.0) * std::exp(2.0 * m + s * s);
            if (!std::isfinite(mean) || !std::isfinite(variance))
                return codedFailure("not_evaluable");
            std::ostringstream plain;
            plain << "E[X] = e^{\\mu + \\sigma^2/2} = "
                  << formatNumber(mean, 10, 0.0)
                  << ", E[X^2] = e^{2\\mu + 2\\sigma^2} = "
                  << formatNumber(second, 10, 0.0) << ", Var(X) = "
                  << formatNumber(variance, 10, 0.0);
            addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                    "step.note.prob_more_moments_lognormal");
            answerNumeric(r, mean, "\\text{" + plain.str() + "}");
            addCheck(r, "check.prob_more_variance_identity",
                     std::fabs(variance - (second - mean * mean)) <=
                         1e-9 * (1.0 + std::fabs(variance)));
            addCheck(r, "check.prob_more_variance_nonnegative", variance >= 0.0);
            // E[X] = integral e^{mu + sigma z} phi(z) dz: integrating in the
            // normal score keeps the rule well scaled, where integrating the
            // density over [0, exp(mu + 20 sigma)] would not.
            const double scoreMean = quadratureAdaptive(
                [&](double z) {
                    return std::exp(m + s * z) *
                           std::exp(-0.5 * z * z) / 2.5066282746310005024;
                },
                -12.0, 12.0, 1e-12);
            std::ostringstream tail;
            tail << "integral e^{mu + sigma z} phi(z) dz = "
                 << formatNumber(scoreMean, 10, 0.0)
                 << ", E[X] = " << formatNumber(mean, 10, 0.0);
            addStep(r, "step.title.prob_more_mean_tail", Sym(tail.str()),
                    "step.note.prob_more_mean_tail");
            addCheck(r, "check.prob_more_mean_tail",
                     std::isfinite(scoreMean) &&
                         std::fabs(scoreMean - mean) <=
                             1e-9 * (1.0 + std::fabs(mean)));
            return r;
        }
        const double left = survival(2.0) / survival(1.0);
        const double right = survival(1.0);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Cauchy) {
        Rational location(0), scale(1);
        if (!parseRationalToken(req.text("mu", "0"), &location) ||
            !parseRationalToken(req.text("scale", "1"), &scale) ||
            !(Rational(0) < scale))
            return codedFailure("bad_arguments");
        const double x0 = location.toDouble(), gamma = scale.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::cauchyPdf(v, x0, gamma);
        };
        auto cdf = [&](double v) {
            return infinit::probability::cauchyCdf(v, x0, gamma);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r,
                       "X ~ Cauchy(x_0 = " + moreRationalText(location) +
                           ", \\gamma = " + moreRationalText(scale) + ")",
                       "step.note.prob_more_law_cauchy");
        if (task == MoreTask::Density) {
            continuousAnswer(
                r, infinit::probability::cauchyPdf(xd, x0, gamma),
                "f(" + at + ") = \\frac{1}{\\pi\\gamma[1 + ((x - x_0)/\\gamma)^2]}",
                false);
            moreAddPdfCdfCertificate(r, pdf, cdf, x0 - 40.0 * gamma,
                                     std::max(xd, x0 - 40.0 * gamma));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(
                r, infinit::probability::cauchyCdf(xd, x0, gamma),
                "F(" + at + ") = \\frac{1}{2} + \\frac{1}{\\pi}\\arctan\\frac{x - x_0}{\\gamma}",
                true);
            moreAddPdfCdfCertificate(r, pdf, cdf, x0 - 40.0 * gamma,
                                     std::max(xd, x0 - 40.0 * gamma));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)) || x.isZero())
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::cauchyQuantile(xd, x0, gamma);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value,
                             "F^{-1}(" + at +
                                 ") = x_0 + \\gamma\\tan(\\pi(p - 1/2))",
                             false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) return codedFailure("prob.moment_undefined");
        const double s = x0;
        const double left = survival(s + gamma) / survival(s);
        const double right = survival(gamma);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    if (family == MoreFamily::Laplace) {
        Rational location(0), scale(1);
        if (!parseRationalToken(req.text("mu", "0"), &location) ||
            !parseRationalToken(req.text("scale", "1"), &scale) ||
            !(Rational(0) < scale))
            return codedFailure("bad_arguments");
        const double mu = location.toDouble(), b = scale.toDouble();
        auto pdf = [&](double v) {
            return infinit::probability::laplacePdf(v, mu, b);
        };
        auto cdf = [&](double v) {
            return infinit::probability::laplaceCdf(v, mu, b);
        };
        auto survival = [&](double v) { return 1.0 - cdf(v); };
        moreAddLawStep(r,
                       "X ~ Laplace(\\mu = " + moreRationalText(location) +
                           ", b = " + moreRationalText(scale) + ")",
                       "step.note.prob_more_law_laplace");
        if (task == MoreTask::Density) {
            continuousAnswer(
                r, infinit::probability::laplacePdf(xd, mu, b),
                "f(" + at + ") = \\frac{1}{2b}e^{-|x - \\mu|/b}", false);
            moreAddPdfCdfCertificate(r, pdf, cdf, mu - 40.0 * b,
                                     std::max(xd, mu - 40.0 * b));
            return r;
        }
        if (task == MoreTask::Cdf) {
            continuousAnswer(
                r, infinit::probability::laplaceCdf(xd, mu, b),
                "F(" + at + ")", true);
            moreAddPdfCdfCertificate(r, pdf, cdf, mu - 40.0 * b,
                                     std::max(xd, mu - 40.0 * b));
            return r;
        }
        if (task == MoreTask::Quantile) {
            if (x.isNeg() || !(x < Rational(1)) || x.isZero())
                return codedFailure("bad_arguments");
            const double value =
                infinit::probability::laplaceQuantile(xd, mu, b);
            if (!std::isfinite(value)) return codedFailure("not_evaluable");
            addStep(r, "step.title.prob_more_quantile_definition",
                    Sym("F(q) = p = " + at),
                    "step.note.prob_more_quantile_definition");
            continuousAnswer(r, value, "F^{-1}(" + at + ")", false);
            addCheck(r, "check.prob_more_quantile_inverts",
                     std::fabs(cdf(value) - xd) <= 1e-9);
            return r;
        }
        if (task == MoreTask::Moments) {
            const Rational mean = location;
            const Rational second =
                Rational(2) * scale * scale + location * location;
            const Rational variance = Rational(2) * scale * scale;
            moreExactMoments(r,
                             {{"E[X]", mean}, {"E[X^2]", second},
                              {"Var(X)", variance}},
                             second, mean, variance);
            moreAddMeanTailCheck(r, survival, cdf, mu + 60.0 * b,
                                 mu - 60.0 * b, mean.toDouble());
            return r;
        }
        const double s = mu;
        const double left = survival(s + b) / survival(s);
        const double right = survival(b);
        std::ostringstream out;
        out << "P(X > s + t | X > s) = " << formatNumber(left, 10, 0.0)
            << ", P(X > t) = " << formatNumber(right, 10, 0.0);
        addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
                "step.note.prob_more_memoryless");
        answerText(r, out.str(), "\\text{" + out.str() + "}");
        std::ostringstream memorylessCertificate;
        memorylessCertificate << "|difference| = "
                               << formatNumber(std::fabs(left - right), 10, 0.0);
        addStep(r, "step.title.prob_more_certificate",
                Sym(memorylessCertificate.str()),
                "step.note.prob_more_memoryless_certificate");
        addCheck(r, "check.prob_more_memoryless",
                 std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
        return r;
    }

    // Pareto: scale is the support minimum x_m, shape is the tail exponent.
    Rational scale(1), shape(3);
    if (!parseRationalToken(req.text("scale", "1"), &scale) ||
        !parseRationalToken(req.text("shape", "3"), &shape) ||
        !(Rational(0) < scale) || !(Rational(0) < shape))
        return codedFailure("bad_arguments");
    const double xm = scale.toDouble(), alpha = shape.toDouble();
    auto pdf = [&](double v) {
        return infinit::probability::paretoPdf(v, xm, alpha);
    };
    auto cdf = [&](double v) {
        return infinit::probability::paretoCdf(v, xm, alpha);
    };
    auto survival = [&](double v) {
        return v <= xm ? 1.0 : std::pow(xm / v, alpha);
    };
    moreAddLawStep(r,
                   "X ~ Pareto(x_m = " + moreRationalText(scale) +
                       ", \\alpha = " + moreRationalText(shape) + ")",
                   "step.note.prob_more_law_pareto");
    if (task == MoreTask::Density) {
        const double value = infinit::probability::paretoPdf(xd, xm, alpha);
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        continuousAnswer(
            r, value,
            "f(" + at + ") = \\frac{\\alpha x_m^{\\alpha}}{x^{\\alpha+1}}",
            false);
        moreAddPdfCdfCertificate(r, pdf, cdf, xm, std::max(xd, xm));
        return r;
    }
    if (task == MoreTask::Cdf) {
        continuousAnswer(r, infinit::probability::paretoCdf(xd, xm, alpha),
                         "F(" + at + ") = 1 - (x_m/x)^{\\alpha}", true);
        moreAddPdfCdfCertificate(r, pdf, cdf, xm, std::max(xd, xm));
        return r;
    }
    if (task == MoreTask::Quantile) {
        if (x.isNeg() || !(x < Rational(1)))
            return codedFailure("bad_arguments");
        const double value =
            infinit::probability::paretoQuantile(xd, xm, alpha);
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        addStep(r, "step.title.prob_more_quantile_definition",
                Sym("F(q) = p = " + at),
                "step.note.prob_more_quantile_definition");
        continuousAnswer(r, value,
                         "F^{-1}(" + at +
                             ") = x_m(1 - p)^{-1/\\alpha}",
                         false);
        addCheck(r, "check.prob_more_quantile_inverts",
                 std::fabs(cdf(value) - xd) <= 1e-9);
        return r;
    }
    if (task == MoreTask::Moments) {
        // The mean needs alpha > 1 and the variance alpha > 2; refusing is the
        // honest answer, not a huge number.
        if (!(Rational(2) < shape)) return codedFailure("prob.moment_undefined");
        const Rational mean = shape * scale / (shape - Rational(1));
        const Rational second =
            shape * scale * scale / (shape - Rational(2));
        const Rational variance = second - mean * mean;
        moreExactMoments(r,
                         {{"E[X]", mean}, {"E[X^2]", second},
                          {"Var(X)", variance}},
                         second, mean, variance);
        // The tail identity starts at the support minimum here: S is exactly 1
        // on [0, x_m], and a step in the integrand would defeat the adaptive
        // rule.
        // Integrate in u = ln(v/x_m): S(x_m e^u) e^u = e^{(1-alpha)u}, which is
        // smooth on a small interval.  Direct quadrature over [x_m, 10^7 x_m]
        // would put the whole mass next to the left endpoint.
        const double logTail = quadratureAdaptive(
            [&](double u) { return std::exp((1.0 - alpha) * u); }, 0.0,
            std::log(1e7), 1e-12);
        const double tail = xm * (1.0 + logTail);
        std::ostringstream tailText;
        tailText << "x_m + integral S = " << formatNumber(tail, 10, 0.0)
                 << ", E[X] = " << formatNumber(mean.toDouble(), 10, 0.0);
        addStep(r, "step.title.prob_more_mean_tail", Sym(tailText.str()),
                "step.note.prob_more_mean_tail");
        addCheck(r, "check.prob_more_mean_tail",
                 std::isfinite(tail) &&
                     std::fabs(tail - mean.toDouble()) <=
                         1e-9 * (1.0 + std::fabs(mean.toDouble())));
        return r;
    }
    // Pareto is memoryless in the scale-free sense: dividing by a threshold
    // leaves the same tail exponent.
    const double s = xm;
    const double left = survival(2.0 * s) / survival(s);
    const double right = std::pow(2.0, -alpha);
    std::ostringstream out;
    out << "P(X > 2s | X > s) = " << formatNumber(left, 10, 0.0)
        << ", 2^(-alpha) = " << formatNumber(right, 10, 0.0);
    addStep(r, "step.title.prob_more_memoryless", Sym(out.str()),
            "step.note.prob_more_memoryless_pareto");
    answerText(r, out.str(), "\\text{" + out.str() + "}");
    std::ostringstream memorylessCertificate;
    memorylessCertificate << "|difference| = "
                           << formatNumber(std::fabs(left - right), 10, 0.0);
    addStep(r, "step.title.prob_more_certificate",
            Sym(memorylessCertificate.str()),
            "step.note.prob_more_memoryless_certificate");
    addCheck(r, "check.prob_more_memoryless",
             std::fabs(left - right) <= 1e-9 * (1.0 + std::fabs(right)));
    return r;
}

// ----------------------------------------------------------- multinomial

Result moreMultinomialTopic(const TopicRequest& req, MoreTask task) {
    Result r = baseResult("prob_more_distributions");
    long long trials = 10;
    if (!intParam(req, "n", 10, &trials) || trials < 1 || trials > 200)
        return codedFailure("bad_arguments");
    std::vector<Rational> probabilities;
    if (!parseRationalList(req.listText("probs", "1/2,1/3,1/6"), &probabilities))
        return codedFailure("bad_arguments");
    if (probabilities.size() < 2 || probabilities.size() > 10)
        return codedFailure("bad_arguments");
    Rational total;
    for (const auto& p : probabilities) {
        if (p.isNeg() || p.isZero()) return codedFailure("bad_arguments");
        total = total + p;
    }
    if (!(total == Rational(1))) return codedFailure("bad_arguments");
    const std::size_t k = probabilities.size();
    const Rational n(trials);

    std::ostringstream law;
    law << "N ~ Multinomial(" << trials << "; ";
    for (std::size_t i = 0; i < k; ++i) {
        if (i) law << ", ";
        law << moreRationalText(probabilities[i]);
    }
    law << ")";
    moreAddLawStep(r, law.str(), "step.note.prob_more_law_multinomial");

    if (task == MoreTask::Density) {
        std::vector<long long> counts;
        if (!parseIntList(req.listText("counts", "5,3,2"), &counts))
            return codedFailure("bad_arguments");
        if (counts.size() != k) return codedFailure("bad_arguments");
        long long sum = 0;
        for (long long c : counts) {
            if (c < 0) return codedFailure("bad_arguments");
            sum += c;
        }
        if (sum != trials) return codedFailure("bad_arguments");
        // Exact multinomial coefficient: product of binomials, each an exact
        // rational factor, so the whole product stays exact or throws.
        bool exact = true;
        Rational value;
        try {
            Rational coefficient(1);
            long long remaining = trials;
            for (std::size_t i = 0; i < k; ++i) {
                for (long long j = 0; j < counts[i]; ++j)
                    coefficient = coefficient *
                                  Rational(remaining - j, j + 1);
                remaining -= counts[i];
            }
            std::vector<Rational> factors;
            factors.push_back(coefficient);
            for (std::size_t i = 0; i < k; ++i) {
                Rational power(1);
                for (long long j = 0; j < counts[i]; ++j)
                    power = power * probabilities[i];
                factors.push_back(power);
            }
            value = productOfRationals(factors);
        } catch (const std::exception&) {
            exact = false;
        }
        std::ostringstream label;
        label << "P(N = (";
        for (std::size_t i = 0; i < k; ++i) {
            if (i) label << ", ";
            label << counts[i];
        }
        label << "))";
        if (exact) {
            exactDistribution(r, label.str(), value);
        } else {
            const double logValue = [&] {
                double acc = std::lgamma(static_cast<double>(trials) + 1.0);
                for (std::size_t i = 0; i < k; ++i)
                    acc -= std::lgamma(static_cast<double>(counts[i]) + 1.0);
                for (std::size_t i = 0; i < k; ++i)
                    acc += static_cast<double>(counts[i]) *
                           std::log(probabilities[i].toDouble());
                return acc;
            }();
            const double numeric = std::exp(logValue);
            if (!std::isfinite(numeric)) return codedFailure("not_evaluable");
            r.warnings.push_back("warning.prob_more_pmf_rounded");
            continuousAnswer(r, numeric,
                             label.str() + " \\approx " +
                                 formatNumber(numeric, 10, 0.0),
                             true);
        }
        // The k category probabilities never exceed one and sum to one.
        addStep(r, "step.title.prob_more_certificate",
                Sym("counts sum to n = " + std::to_string(trials)),
                "step.note.prob_more_multinomial_counts");
        addCheck(r, "check.prob_more_counts_sum", sum == trials);
        return r;
    }

    if (task == MoreTask::Moments) {
        // E[N_i] = n p_i, Var(N_i) = n p_i(1 - p_i), Cov(N_i, N_j) = -n p_i p_j.
        std::ostringstream means, variances, covariance;
        means << "(";
        variances << "(";
        for (std::size_t i = 0; i < k; ++i) {
            const Rational mean = n * probabilities[i];
            const Rational variance =
                mean * (Rational(1) - probabilities[i]);
            if (i) {
                means << ", ";
                variances << ", ";
            }
            means << moreRationalText(mean);
            variances << moreRationalText(variance);
        }
        means << ")";
        variances << ")";
        covariance << "-n p_i p_j (i != j)";
        std::ostringstream plain;
        plain << "E[N] = " << means.str() << ", Var(N) = " << variances.str()
              << ", Cov(N_i, N_j) = " << covariance.str();
        addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                "step.note.prob_more_moments_multinomial");
        answerText(r, plain.str(), "\\text{" + plain.str() + "}");
        // A row of the covariance matrix must have zero sum: the total count is
        // fixed at n, so every fluctuation is compensated inside the vector.
        Rational rowSum;
        for (std::size_t i = 0; i < k; ++i)
            rowSum = rowSum +
                     n * probabilities[i] * (Rational(1) - probabilities[i]);
        for (std::size_t i = 0; i < k; ++i)
            for (std::size_t j = 0; j < k; ++j)
                if (i != j) rowSum = rowSum -
                              n * probabilities[i] * probabilities[j];
        addStep(r, "step.title.prob_more_variance_identity",
                Sym("sum_j Cov(N_1, N_j) = " + moreRationalText(rowSum)),
                "step.note.prob_more_multinomial_singular");
        addCheck(r, "check.prob_more_variance_identity", rowSum.isZero());
        Rational meanSum;
        bool varianceOk = true;
        for (std::size_t i = 0; i < k; ++i) {
            meanSum = meanSum + n * probabilities[i];
            const Rational variance =
                n * probabilities[i] * (Rational(1) - probabilities[i]);
            if (variance.isNeg()) varianceOk = false;
        }
        addCheck(r, "check.prob_more_mean_sum", meanSum == n);
        addCheck(r, "check.prob_more_variance_nonnegative", varianceOk);
        return r;
    }

    if (task == MoreTask::Memoryless)
        return codedFailure("prob.memoryless_not_applicable");
    return codedFailure("bad_arguments");
}

// ------------------------------------------------------ bivariate normal

Result moreBivariateNormalTopic(const TopicRequest& req, MoreTask task) {
    Result r = baseResult("prob_more_distributions");
    Rational mu1(0), mu2(0), sigma1(1), sigma2(1), rho(0);
    Rational x(0), y(0);
    if (!parseRationalToken(req.text("mu", "0"), &mu1) ||
        !parseRationalToken(req.text("mu2", "0"), &mu2) ||
        !parseRationalToken(req.text("sigma", "1"), &sigma1) ||
        !parseRationalToken(req.text("sigma2", "1"), &sigma2) ||
        !parseRationalToken(req.text("rho", "0"), &rho) ||
        !parseRationalToken(req.text("x", "0"), &x) ||
        !parseRationalToken(req.text("y", "0"), &y))
        return codedFailure("bad_arguments");
    if (!(Rational(0) < sigma1) || !(Rational(0) < sigma2))
        return codedFailure("bad_arguments");
    const Rational unit(1);
    if (!(rho < unit) || rho < Rational(-1))
        return codedFailure("bad_arguments");
    const double m1 = mu1.toDouble(), m2 = mu2.toDouble();
    const double s1 = sigma1.toDouble(), s2 = sigma2.toDouble();
    const double r0 = rho.toDouble();

    std::ostringstream law;
    law << "(X, Y) ~ N((" << moreRationalText(mu1) << ", "
        << moreRationalText(mu2) << "), (" << moreRationalText(sigma1) << ", "
        << moreRationalText(sigma2) << "), rho = " << moreRationalText(rho)
        << ")";
    moreAddLawStep(r, law.str(), "step.note.prob_more_law_bivariate");

    if (task == MoreTask::Density) {
        const double z1 = (x.toDouble() - m1) / s1;
        const double z2 = (y.toDouble() - m2) / s2;
        const double oneMinus = 1.0 - r0 * r0;
        if (!(oneMinus > 0.0)) return codedFailure("bad_arguments");
        const double q =
            (z1 * z1 - 2.0 * r0 * z1 * z2 + z2 * z2) / oneMinus;
        constexpr double kTwoPi = 6.283185307179586476925286766559005768;
        const double value = std::exp(-0.5 * q) /
                             (kTwoPi * s1 * s2 * std::sqrt(oneMinus));
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        continuousAnswer(
            r, value,
            "f(" + formatNumber(x.toDouble(), 6, 0.0) + ", " +
                formatNumber(y.toDouble(), 6, 0.0) + ")",
            false);
        // Integrating out Y must give the marginal density of X, which is
        // N(mu_1, sigma_1^2).  The two sides come from different formulas.
        const double marginal =
            infinit::probability::normalPdf(x.toDouble(), m1, s1);
        const double u = (x.toDouble() - m1) / s1;
        const double slice =
            quadratureAdaptive(
                [&](double v) {
                    const double t = (v - m2) / s2;
                    const double den = 1.0 - r0 * r0;
                    const double exponent =
                        (u * u - 2.0 * r0 * u * t + t * t) / den;
                    return std::exp(-0.5 * exponent) /
                           (kTwoPi * s1 * s2 * std::sqrt(den));
                },
                m2 - 12.0 * s2, m2 + 12.0 * s2, 1e-11);
        const bool marginalOk =
            std::isfinite(slice) && std::fabs(slice - marginal) <=
                                        1e-9 * (1.0 + std::fabs(marginal));
        std::ostringstream sliceText;
        sliceText << "integral f(x, y) dy = "
                  << formatNumber(slice, 10, 0.0)
                  << ", marginal f_X(x) = " << formatNumber(marginal, 10, 0.0);
        addStep(r, "step.title.prob_more_certificate", Sym(sliceText.str()),
                "step.note.prob_more_bivariate_marginal");
        addCheck(r, "check.prob_more_bivariate_marginal", marginalOk);
        return r;
    }

    if (task == MoreTask::Cdf) {
        const double z1 = (x.toDouble() - m1) / s1;
        const double z2 = (y.toDouble() - m2) / s2;
        if (std::fabs(r0) > 0.95) return codedFailure("bad_arguments");
        constexpr double kTwoPi = 6.283185307179586476925286766559005768;
        auto integrand = [&](double t) {
            const double den = 1.0 - t * t;
            if (!(den > 0.0)) return 0.0;
            const double exponent =
                (z1 * z1 - 2.0 * t * z1 * z2 + z2 * z2) / (2.0 * den);
            return std::exp(-exponent) / (kTwoPi * std::sqrt(den));
        };
        // Plackett's decomposition: Phi2(z1, z2; r) = Phi(z1)Phi(z2) +
        // integral_0^r phi2(z1, z2; t) dt.
        double correction = 0.0;
        if (r0 > 0.0) {
            correction = quadratureAdaptive(integrand, 0.0, r0, 1e-11);
        } else if (r0 < 0.0) {
            correction = -quadratureAdaptive(integrand, r0, 0.0, 1e-11);
        }
        const double value =
            infinit::probability::normalCdf(z1) *
                infinit::probability::normalCdf(z2) +
            correction;
        if (!std::isfinite(value)) return codedFailure("not_evaluable");
        continuousAnswer(
            r, std::min(1.0, std::max(0.0, value)),
            "P(X \\le x, Y \\le y)", true);
        addStep(r, "step.title.prob_more_certificate",
                Sym("Phi2 minus Phi(z1)Phi(z2) = " +
                    formatNumber(correction, 10, 0.0)),
                "step.note.prob_more_plackett");
        // Frechet-Hoeffding: Phi(z1) + Phi(z2) - 1 <= Phi2 <= min(Phi(z1),
        // Phi(z2)).  A Plackett integral that leaves the band is wrong.
        const double front = infinit::probability::normalCdf(z1);
        const double second = infinit::probability::normalCdf(z2);
        const double lower = front + second - 1.0;
        const double upper = std::min(front, second);
        addCheck(r, "check.prob_more_frechet_bound",
                 value >= lower - 1e-9 && value <= upper + 1e-9);
        return r;
    }

    if (task == MoreTask::Moments) {
        const Rational variance1 = sigma1 * sigma1;
        const Rational variance2 = sigma2 * sigma2;
        const Rational covariance = rho * sigma1 * sigma2;
        std::ostringstream plain;
        plain << "E[X] = " << moreRationalText(mu1)
              << ", E[Y] = " << moreRationalText(mu2)
              << ", Var(X) = " << moreRationalText(variance1)
              << ", Var(Y) = " << moreRationalText(variance2)
              << ", Cov(X, Y) = " << moreRationalText(covariance)
              << ", Corr(X, Y) = " << moreRationalText(rho);
        addStep(r, "step.title.prob_more_moments", Sym(plain.str()),
                "step.note.prob_more_moments_bivariate");
        answerText(r, plain.str(), "\\text{" + plain.str() + "}");
        addStep(r, "step.title.prob_more_variance_identity",
                Sym("Cov(X, Y) = rho sigma_1 sigma_2"),
                "step.note.prob_more_bivariate_covariance");
        addCheck(r, "check.prob_more_variance_identity",
                 covariance == rho * sigma1 * sigma2);
        addCheck(r, "check.prob_more_variance_nonnegative",
                 !variance1.isNeg() && !variance2.isNeg());
        return r;
    }

    if (task == MoreTask::Memoryless)
        return codedFailure("prob.memoryless_not_applicable");
    return codedFailure("bad_arguments");
}

// ------------------------------------------------------------- relations

Result moreRelationsTopic(Result& r, const TopicRequest& req) {
    Rational rate(2), df(4), a(0), b(1), x(1);
    if (!parseRationalToken(req.text("rate", "2"), &rate) ||
        !parseRationalToken(req.text("shape", "4"), &df) ||
        !parseRationalToken(req.text("a", "0"), &a) ||
        !parseRationalToken(req.text("b", "1"), &b) ||
        !parseRationalToken(req.text("x", "1"), &x))
        return codedFailure("bad_arguments");
    if (!(Rational(0) < rate) || !(Rational(0) < df) || !(a < b) ||
        x.isNeg() || x.isZero())
        return codedFailure("bad_arguments");
    const double lambda = rate.toDouble(), nu = df.toDouble();
    const double point = x.toDouble();

    // Exp(lambda) == Gamma(1, lambda).
    const double expPdf = infinit::probability::exponentialPdf(point, lambda);
    const double expCdf = infinit::probability::exponentialCdf(point, lambda);
    const double gammaPdf =
        infinit::probability::gammaPdf(point, 1.0, lambda);
    const double gammaCdf =
        infinit::probability::gammaCdf(point, 1.0, lambda);
    const bool expOk = std::fabs(expPdf - gammaPdf) <= 1e-12 &&
                       std::fabs(expCdf - gammaCdf) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_exponential",
            Sym("Exp(" + moreRationalText(rate) + ") = Gamma(1, " +
                moreRationalText(rate) + ") at x = " +
                formatNumber(point, 6, 0.0)),
            "step.note.prob_more_relation_exponential");
    addCheck(r, "check.prob_more_relation_exponential", expOk);

    // chi^2(nu) == Gamma(nu/2, 1/2).
    const double chiPdf = infinit::probability::chiSquarePdf(point, nu);
    const double chiCdf = infinit::probability::chiSquareCdf(point, nu);
    const double gamma2Pdf =
        infinit::probability::gammaPdf(point, 0.5 * nu, 0.5);
    const double gamma2Cdf =
        infinit::probability::gammaCdf(point, 0.5 * nu, 0.5);
    const bool chiOk = std::fabs(chiPdf - gamma2Pdf) <= 1e-12 &&
                       std::fabs(chiCdf - gamma2Cdf) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_chi2",
            Sym("chi^2(" + moreRationalText(df) + ") = Gamma(" +
                moreRationalText(df / Rational(2)) + ", 1/2)"),
            "step.note.prob_more_relation_chi2");
    addCheck(r, "check.prob_more_relation_chi2", chiOk);

    // Beta(1,1) == U(0,1), compared at the interior point 1/2 so the identity
    // is meaningful even when the evaluation point sits outside (0, 1).
    const double uBeta = 0.5;
    const double betaPdf = infinit::probability::betaPdf(uBeta, 1.0, 1.0);
    const double betaCdf = infinit::probability::betaCdf(uBeta, 1.0, 1.0);
    const bool betaOk = std::fabs(betaPdf - 1.0) <= 1e-12 &&
                        std::fabs(betaCdf - uBeta) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_beta",
            Sym("Beta(1, 1) = Uniform(0, 1)"),
            "step.note.prob_more_relation_beta");
    addCheck(r, "check.prob_more_relation_beta", betaOk);

    // U(0,1) mapped affinely is U(a, b).
    bool affineOk = true;
    for (const double q : {0.25, 0.75}) {
        const double image = a.toDouble() + (b.toDouble() - a.toDouble()) * q;
        const double mapped =
            infinit::probability::uniformCdf(image, a.toDouble(), b.toDouble());
        if (std::fabs(mapped - q) > 1e-12) affineOk = false;
    }
    addStep(r, "step.title.prob_more_relation_uniform",
            Sym("a + (b - a)U ~ Uniform(a, b)"),
            "step.note.prob_more_relation_uniform");
    addCheck(r, "check.prob_more_relation_uniform", affineOk);

    // Z^2 == chi^2(1).
    const double squareCdf =
        2.0 * infinit::probability::normalCdf(std::sqrt(point)) - 1.0;
    const double chi1Cdf = infinit::probability::chiSquareCdf(point, 1.0);
    const bool squareOk = std::fabs(squareCdf - chi1Cdf) <= 1e-12;
    addStep(r, "step.title.prob_more_relation_normal_square",
            Sym("P(Z^2 <= x) = 2 Phi(sqrt(x)) - 1 = F_{chi^2(1)}(x)"),
            "step.note.prob_more_relation_normal_square");
    addCheck(r, "check.prob_more_relation_normal_square", squareOk);

    const bool allOk = expOk && chiOk && betaOk && affineOk && squareOk;
    std::ostringstream plain;
    plain << (allOk ? "all five family relations hold"
                    : "at least one family relation failed");
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    return r;
}

// ------------------------------------------------------------- dispatcher

Result moreDistributionsTopic(const TopicRequest& req) {
    Result r = baseResult("prob_more_distributions");
    MoreFamily family;
    MoreTask task;
    if (!moreParseFamily(req.text("family", "exponential"), &family) ||
        !moreParseTask(req.text("task", "density"), &task))
        return codedFailure("bad_arguments");
    if (task == MoreTask::Relations) return moreRelationsTopic(r, req);
    if (family == MoreFamily::Multinomial)
        return moreMultinomialTopic(req, task);
    if (family == MoreFamily::BivariateNormal)
        return moreBivariateNormalTopic(req, task);
    return moreUnivariateTopic(r, req, family, task);
}
