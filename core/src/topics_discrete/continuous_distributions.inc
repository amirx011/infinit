// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// -------------------------------------------------- continuous distributions

Result continuousAnswer(Result& r, double value, const std::string& latex,
                        bool isProbability) {
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    addStep(r, "step.title.evaluate_the_expression", Sym(latex),
            "step.note.no_elementary_closed_form");
    answerNumeric(r, value, latex + " \\approx " + formatNumber(value, 10, 0.0));
    if (isProbability) {
        addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    } else {
        addCheck(r, "check.definition_applies", true);
    }
    return r;
}

enum class ContinuousKind { Pdf, Cdf, Quantile };

bool parseContinuousKind(const std::string& text, ContinuousKind* out) {
    if (text == "pdf") {
        *out = ContinuousKind::Pdf;
        return true;
    }
    if (text == "cdf") {
        *out = ContinuousKind::Cdf;
        return true;
    }
    if (text == "quantile") {
        *out = ContinuousKind::Quantile;
        return true;
    }
    return false;
}

/// A quantile is only defined on the open unit interval; at the ends the
/// answer would be a limit (0, infinity or the support edge), not a number.
bool continuousInputValid(ContinuousKind kind, double x) {
    return kind != ContinuousKind::Quantile || (x > 0.0 && x < 1.0);
}

Result continuousKindAnswer(Result& r, ContinuousKind kind, double pdf,
                            double cdf, double quantile,
                            const std::string& pdfLatex,
                            const std::string& cdfLatex,
                            const std::string& quantileLatex) {
    switch (kind) {
    case ContinuousKind::Pdf:
        return continuousAnswer(r, pdf, pdfLatex, false);
    case ContinuousKind::Cdf:
        return continuousAnswer(r, cdf, cdfLatex, true);
    case ContinuousKind::Quantile:
        return continuousAnswer(r, quantile, quantileLatex, false);
    }
    return codedFailure("bad_arguments");
}

std::string continuousArg(double x) { return formatNumber(x, 6, 0.0); }

Result normalTopic(const TopicRequest& req) {
    Result r = baseResult("prob_normal");
    const double x = req.number("x", 1.0);
    const double mu = req.number("mu", 0.0);
    const double sigma = req.number("sigma", 1.0);
    if (!std::isfinite(x) || !std::isfinite(mu) || !(sigma > 0.0)) {
        return codedFailure("bad_arguments");
    }
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) ||
        !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::normalPdf(x, mu, sigma),
        infinit::probability::normalCdf(x, mu, sigma),
        infinit::probability::normalQuantile(x, mu, sigma),
        "\\phi_{" + continuousArg(mu) + "," + continuousArg(sigma) + "}(" +
            continuousArg(x) + ")",
        "\\Phi(" + continuousArg(x) + ")",
        "\\Phi^{-1}(" + continuousArg(x) + ")");
}

Result gammaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_gamma");
    const double x = req.number("x", 2.0);
    const double shape = req.number("shape", 3.0);
    const double rate = req.number("rate", 2.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) ||
        !(shape > 0.0) || !(rate > 0.0) || !std::isfinite(x) ||
        !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    // x is the evaluation point, except for a quantile where it is the
    // probability; the same contract as the normal workbench.
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::gammaPdf(x, shape, rate),
        infinit::probability::gammaCdf(x, shape, rate),
        infinit::probability::gammaQuantile(x, shape, rate),
        "f_{" + continuousArg(shape) + "," + continuousArg(rate) + "}(" + at +
            ")",
        "P(X \\le " + at + ")", "F^{-1}(" + at + ")");
}

Result betaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_beta");
    const double x = req.number("x", 0.4);
    const double a = req.number("a", 2.0);
    const double b = req.number("b", 3.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(a > 0.0) ||
        !(b > 0.0) || !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    const std::string at = continuousArg(x);
    if (kind != ContinuousKind::Quantile && (x < 0.0 || x > 1.0))
        return codedFailure("bad_arguments");
    return continuousKindAnswer(
        r, kind, infinit::probability::betaPdf(x, a, b),
        infinit::probability::betaCdf(x, a, b),
        infinit::probability::betaQuantile(x, a, b),
        "f_{" + continuousArg(a) + "," + continuousArg(b) + "}(" + at + ")",
        "P(X \\le " + at + ")", "F^{-1}(" + at + ")");
}

Result chiSquareTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chi2");
    const double x = req.number("x", 3.5);
    const double df = req.number("df", 4.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df > 0.0) ||
        !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::chiSquarePdf(x, df),
        infinit::probability::chiSquareCdf(x, df),
        infinit::probability::chiSquareQuantile(x, df),
        "f_{" + continuousArg(df) + "}(" + at + ")",
        "P(\\chi^2_{" + continuousArg(df) + "} \\le " + at + ")",
        "F^{-1}(" + at + ")");
}

Result studentTTopic(const TopicRequest& req) {
    Result r = baseResult("prob_t");
    const double x = req.number("x", 1.5);
    const double df = req.number("df", 10.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df > 0.0) ||
        !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::studentTPdf(x, df),
        infinit::probability::studentTCdf(x, df),
        infinit::probability::studentTQuantile(x, df),
        "f_{" + continuousArg(df) + "}(" + at + ")",
        "P(t_{" + continuousArg(df) + "} \\le " + at + ")",
        "F^{-1}(" + at + ")");
}

Result fTopic(const TopicRequest& req) {
    Result r = baseResult("prob_f");
    const double x = req.number("x", 2.0);
    const double df1 = req.number("df1", 5.0);
    const double df2 = req.number("df2", 10.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df1 > 0.0) ||
        !(df2 > 0.0) || !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::fPdf(x, df1, df2),
        infinit::probability::fCdf(x, df1, df2),
        infinit::probability::fQuantile(x, df1, df2),
        "f_{" + continuousArg(df1) + "," + continuousArg(df2) + "}(" + at + ")",
        "P(F_{" + continuousArg(df1) + "," + continuousArg(df2) + "} \\le " +
            at + ")",
        "F^{-1}(" + at + ")");
}

