// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
// -------------------------------------------------- descriptive statistics

Result describeTopic(const TopicRequest& req) {
    Result r = baseResult("prob_describe");
    std::vector<double> data;
    if (!parseDoubleList(req.listText("data", "2,4,4,4,5,5,7,9"), &data)) {
        return codedFailure("bad_arguments");
    }
    // The sample standard deviation needs at least two observations; a single
    // value has no spread, and reporting s = 0 would be a wrong answer.
    if (data.size() < 2) return codedFailure("bad_arguments");
    WelfordStats stats;
    for (const double v : data) stats.push(v);
    std::vector<double> sorted = data;
    std::sort(sorted.begin(), sorted.end());
    const double mean = stats.mean;
    const double sd = stats.sampleSd();
    const double q1 = quantileType7(sorted, 0.25);
    const double median = quantileType7(sorted, 0.5);
    const double q3 = quantileType7(sorted, 0.75);
    std::ostringstream plain;
    plain << "n = " << data.size() << ", mean = " << formatNumber(mean, 8, 0.0)
          << ", s = " << formatNumber(sd, 8, 0.0)
          << ", median = " << formatNumber(median, 8, 0.0)
          << ", Q1 = " << formatNumber(q1, 8, 0.0)
          << ", Q3 = " << formatNumber(q3, 8, 0.0)
          << ", range = [" << formatNumber(stats.minimum, 8, 0.0) << ", "
          << formatNumber(stats.maximum, 8, 0.0) << "]";
    addStep(r, "step.title.read_the_inputs",
            Sym(std::to_string(data.size()) + " observations"),
            "step.note.algorithm_runs_on_the_given_data");
    addStep(r, "step.title.assemble_the_answer",
            Sym("mean = sum x_i / n,  s^2 = sum (x_i - mean)^2 / (n - 1)"),
            "step.note.result_rounded_for_display");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = mean;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        "\\bar{x} = " + formatNumber(mean, 8, 0.0) + ",\\quad s = " +
        formatNumber(sd, 8, 0.0) + ",\\quad \\tilde{x} = " +
        formatNumber(median, 8, 0.0);
    addCheck(r, "check.values_are_consistent", data.size() >= 2);
    return r;
}

Result correlationTopic(const TopicRequest& req) {
    Result r = baseResult("prob_correlation");
    std::vector<double> x, y;
    if (!parseDoubleList(req.listText("x", "1,2,3,4,5"), &x) ||
        !parseDoubleList(req.listText("y", "2,4,5,4,5"), &y)) {
        return codedFailure("bad_arguments");
    }
    if (x.size() != y.size() || x.size() < 3) return codedFailure("bad_arguments");
    const bool spearman = req.text("method", "pearson") == "spearman";
    const double value = spearman ? infinit::probability::spearmanCorrelation(x, y)
                                  : infinit::probability::pearsonCorrelation(x, y);
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    const std::string symbol = spearman ? "\\rho" : "r";
    addStep(r, "step.title.compute_the_statistic",
            Sym(spearman ? "Spearman rank correlation"
                         : "Pearson correlation coefficient"),
            "step.note.algorithm_runs_on_the_given_data");
    answerNumeric(r, value, symbol + " = " + formatNumber(value, 10, 0.0));
    addCheck(r, "check.values_are_consistent", value >= -1.0 && value <= 1.0);
    return r;
}

Result regressionTopic(const TopicRequest& req) {
    Result r = baseResult("prob_regression");
    std::vector<double> x, y;
    if (!parseDoubleList(req.listText("x", "1,2,3,4,5"), &x) ||
        !parseDoubleList(req.listText("y", "2,4,5,4,5"), &y)) {
        return codedFailure("bad_arguments");
    }
    if (x.size() != y.size() || x.size() < 3) return codedFailure("bad_arguments");
    RegressionResult fit;
    if (!infinit::probability::simpleLinearRegression(x, y, &fit)) {
        return codedFailure(fit.failure.empty() ? "bad_arguments" : fit.failure);
    }
    const double slope = fit.coefficients.size() > 1 ? fit.coefficients[1] : 0.0;
    const double intercept = fit.coefficients.empty() ? 0.0 : fit.coefficients[0];
    std::ostringstream plain;
    plain << "y = " << formatNumber(slope, 8, 0.0) << " x "
          << (intercept < 0 ? "- " : "+ ") << formatNumber(std::fabs(intercept), 8, 0.0)
          << ", R^2 = " << formatNumber(fit.rSquared, 8, 0.0);
    addStep(r, "step.title.compute_the_statistic",
            Sym("ordinary least squares"), "step.note.algorithm_runs_on_the_given_data");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = slope;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        "\\hat{y} = " + formatNumber(slope, 8, 0.0) + "x " +
        (intercept < 0 ? "- " : "+ ") + formatNumber(std::fabs(intercept), 8, 0.0) +
        ",\\quad R^2 = " + formatNumber(fit.rSquared, 8, 0.0);
    addCheck(r, "check.values_are_consistent", fit.rSquared >= 0.0);
    return r;
}

// ------------------------------------------------------------ hypothesis tests

Result testAnswer(Result& r, const TestResult& test, const std::string& statisticName) {
    if (!test.ok || !std::isfinite(test.statistic) || !std::isfinite(test.pValue)) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.compute_the_statistic",
            Sym(statisticName + ",  df = " + formatNumber(test.degreesOfFreedom, 6, 0.0)),
            "step.note.no_elementary_closed_form");
    std::ostringstream plain;
    plain << statisticName << " = " << formatNumber(test.statistic, 8, 0.0)
          << ", p = " << formatNumber(test.pValue, 8, 0.0);
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = test.pValue;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        statisticName + " = " + formatNumber(test.statistic, 8, 0.0) +
        ",\\quad p = " + formatNumber(test.pValue, 8, 0.0);
    addCheck(r, "check.probability_is_valid",
             test.pValue >= 0.0 && test.pValue <= 1.0);
    return r;
}

Result zTestTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ztest");
    std::vector<double> sample;
    if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double mu0 = req.number("mu0", 0.0);
    const double sigma = req.number("sigma", 1.0);
    if (sample.size() < 2 || !(sigma > 0.0)) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::zTest(sample, mu0, sigma, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "z");
}

Result tTestOneTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ttest");
    std::vector<double> sample;
    if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double mu0 = req.number("mu0", 0.0);
    if (sample.size() < 2) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::oneSampleTTest(sample, mu0, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "t");
}

Result tTestTwoTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ttest2");
    std::vector<double> a, b;
    if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &a) ||
        !parseDoubleList(req.listText("data2", "2,3,4,5,6"), &b)) {
        return codedFailure("bad_arguments");
    }
    if (a.size() < 2 || b.size() < 2) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::twoSampleTTest(a, b, false, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "t");
}

Result chiSquareGofTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chisq_gof");
    std::vector<double> observed, expected;
    if (!parseDoubleList(req.listText("observed", "10,20,30,40"), &observed) ||
        !parseDoubleList(req.listText("expected", "25,25,25,25"), &expected)) {
        return codedFailure("bad_arguments");
    }
    if (observed.size() != expected.size() || observed.empty()) {
        return codedFailure("bad_arguments");
    }
    TestResult test;
    if (!infinit::probability::chiSquareGoodnessOfFit(observed, expected, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "\\chi^2");
}

Result anovaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_anova");
    const std::string raw = req.listText("groups", "1,2,3;4,5,6;7,8,9");
    std::vector<std::vector<double>> groups;
    for (const auto& token : splitOn(raw, ';', '\n')) {
        std::vector<double> group;
        if (!parseDoubleList(token, &group)) return codedFailure("bad_arguments");
        groups.push_back(group);
    }
    if (groups.size() < 2) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::oneWayAnova(groups, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "F");
}

Result confidenceIntervalTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ci");
    std::vector<double> sample;
    if (!parseDoubleList(req.listText("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double level = req.number("level", 0.95);
    if (sample.size() < 2 || !(level > 0.0 && level < 1.0)) {
        return codedFailure("bad_arguments");
    }
    double lower = 0.0, upper = 0.0;
    if (!infinit::probability::confidenceIntervalMean(sample, level, &lower,
                                                      &upper)) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.compute_the_statistic",
            Sym("mean +/- t * s / sqrt(n)"),
            "step.note.no_elementary_closed_form");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = (lower + upper) / 2.0;
    r.solution = Sym("[" + formatNumber(lower, 8, 0.0) + ", " +
                     formatNumber(upper, 8, 0.0) + "]");
    r.solutionLatex = "\\left[" + formatNumber(lower, 8, 0.0) + ",\\ " +
                      formatNumber(upper, 8, 0.0) + "\\right]";
    addCheck(r, "check.values_are_consistent", lower <= upper);
    return r;
}

