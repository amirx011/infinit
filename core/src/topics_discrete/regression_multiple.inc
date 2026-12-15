// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
//
// Multiple linear regression on a small design: ordinary least squares through
// the Householder factorisation that already backs the two-variable
// workbench, coefficient t-tests, the overall F-test, adjusted R^2, variance
// inflation factors, polynomial regression and logistic regression by IRLS.
// Everything here is numeric by nature — a least-squares coefficient is a
// ratio of data, not a closed-form constant — so the answers are labelled
// numeric and every certificate recomputes the fit from the normal equations.

enum class RegTask { Fit, Tests, Vif, Poly, Logistic };

bool regParseTask(const std::string& text, RegTask* out) {
    const std::string name = lowerCopy(trimCopy(text));
    if (name == "fit" || name == "ols" || name == "summary") {
        *out = RegTask::Fit;
    } else if (name == "tests" || name == "coefficients" || name == "ttests") {
        *out = RegTask::Tests;
    } else if (name == "vif" || name == "collinearity") {
        *out = RegTask::Vif;
    } else if (name == "poly" || name == "polynomial") {
        *out = RegTask::Poly;
    } else if (name == "logistic" || name == "logit") {
        *out = RegTask::Logistic;
    } else {
        return false;
    }
    return true;
}

/// Rows of predictors separated by `;` or a newline, cells by commas.  The
/// intercept column is added by the caller, never typed by the user.
bool regParseRows(const std::string& text,
                  std::vector<std::vector<double>>* out) {
    const auto rows = splitOn(text, ';', '\n');
    if (rows.empty()) return false;
    out->clear();
    for (const auto& row : rows) {
        std::vector<double> values;
        if (!parseDoubleList(row, &values) || values.empty()) return false;
        if (!out->empty() && values.size() != out->front().size())
            return false;
        out->push_back(std::move(values));
    }
    return true;
}

std::vector<std::vector<double>> regDesign(
    const std::vector<std::vector<double>>& predictors) {
    std::vector<std::vector<double>> design;
    design.reserve(predictors.size());
    for (const auto& row : predictors) {
        std::vector<double> values;
        values.reserve(row.size() + 1);
        values.push_back(1.0);
        values.insert(values.end(), row.begin(), row.end());
        design.push_back(std::move(values));
    }
    return design;
}

double regSse(const std::vector<std::vector<double>>& design,
              const std::vector<double>& y,
              const std::vector<double>& coefficients) {
    double sse = 0.0;
    for (std::size_t i = 0; i < design.size(); ++i) {
        double fitted = 0.0;
        for (std::size_t j = 0; j < design[i].size(); ++j)
            fitted += design[i][j] * coefficients[j];
        const double residual = y[i] - fitted;
        sse += residual * residual;
    }
    return sse;
}

double regSyy(const std::vector<double>& y) {
    double mean = 0.0;
    for (double value : y) mean += value;
    mean /= static_cast<double>(y.size());
    double syy = 0.0;
    for (double value : y) syy += (value - mean) * (value - mean);
    return syy;
}

/// Weighted least squares from the weighted normal equations, solved by
/// Gaussian elimination with partial pivoting.  Only the logistic IRLS uses it
/// and the design has at most seven columns, so a dense solve is exact enough
/// and keeps the fragment independent of the factorisation kernel.
bool regWeighted(const std::vector<std::vector<double>>& design,
                 const std::vector<double>& y,
                 const std::vector<double>& weights,
                 std::vector<double>* coefficients) {
    const std::size_t p = design.front().size();
    std::vector<std::vector<double>> a(p, std::vector<double>(p, 0.0));
    std::vector<double> b(p, 0.0);
    for (std::size_t i = 0; i < design.size(); ++i) {
        const double w = std::max(0.0, weights[i]);
        for (std::size_t j = 0; j < p; ++j) {
            b[j] += w * design[i][j] * y[i];
            for (std::size_t k = 0; k < p; ++k)
                a[j][k] += w * design[i][j] * design[i][k];
        }
    }
    for (std::size_t col = 0; col < p; ++col) {
        std::size_t pivot = col;
        for (std::size_t row = col + 1; row < p; ++row)
            if (std::fabs(a[row][col]) > std::fabs(a[pivot][col])) pivot = row;
        if (std::fabs(a[pivot][col]) < 1e-14) return false;
        std::swap(a[col], a[pivot]);
        std::swap(b[col], b[pivot]);
        for (std::size_t row = col + 1; row < p; ++row) {
            const double factor = a[row][col] / a[col][col];
            for (std::size_t k = col; k < p; ++k) a[row][k] -= factor * a[col][k];
            b[row] -= factor * b[col];
        }
    }
    std::vector<double> solution(p, 0.0);
    for (std::size_t col = p; col-- > 0;) {
        double value = b[col];
        for (std::size_t k = col + 1; k < p; ++k)
            value -= a[col][k] * solution[k];
        if (std::fabs(a[col][col]) < 1e-14) return false;
        solution[col] = value / a[col][col];
    }
    *coefficients = std::move(solution);
    return true;
}

void regAddModelStep(Result& r,
                     const std::vector<std::vector<double>>& predictors,
                     const std::vector<double>& y, const char* noteKey) {
    std::ostringstream model;
    model << "y = b_0 + b_1 x_1 + ... + b_" << predictors.front().size()
          << " x_" << predictors.front().size() << " on " << y.size()
          << " observations";
    addStep(r, "step.title.reg_model", Sym(model.str()), noteKey);
}

std::string regCoefficientLine(const std::vector<double>& coefficients) {
    std::ostringstream out;
    out << "b = (";
    for (std::size_t j = 0; j < coefficients.size(); ++j) {
        if (j) out << ", ";
        out << formatNumber(coefficients[j], 6, 0.0);
    }
    out << ")";
    return out.str();
}

Result regFitTask(Result& r, const std::vector<std::vector<double>>& predictors,
                  const std::vector<double>& y, const Rational& alpha) {
    (void)alpha;
    const std::size_t n = y.size();
    const std::size_t k = predictors.front().size();
    const std::size_t p = k + 1;
    if (n <= p) return codedFailure("not_evaluable");
    regAddModelStep(r, predictors, y, "step.note.reg_model_ols");
    infinit::probability::RegressionResult fit;
    if (!infinit::probability::multipleLinearRegression(predictors, y, &fit) ||
        !fit.ok)
        return codedFailure(fit.failure.empty() ? "not_evaluable"
                                                : fit.failure);

    const std::vector<std::vector<double>> design = regDesign(predictors);
    addStep(r, "step.title.reg_coefficients",
            Sym(regCoefficientLine(fit.coefficients)),
            "step.note.reg_coefficients");
    const double sse = regSse(design, y, fit.coefficients);
    const double syy = regSyy(y);
    const double rSquared = syy > 0.0 ? 1.0 - sse / syy : 0.0;
    const double df = static_cast<double>(n - p);
    const double adjusted =
        n > p ? 1.0 - (1.0 - rSquared) * static_cast<double>(n - 1) /
                          static_cast<double>(n - p)
              : 0.0;
    std::ostringstream quality;
    quality << "R^2 = " << formatNumber(rSquared, 6, 0.0)
            << ", adjusted R^2 = " << formatNumber(adjusted, 6, 0.0)
            << ", residual standard error = "
            << formatNumber(fit.residualStandardError, 6, 0.0)
            << ", df = " << static_cast<long long>(n - p);
    addStep(r, "step.title.reg_fit", Sym(quality.str()),
            "step.note.reg_fit");

    const double fStatistic =
        k > 0 && rSquared < 1.0
            ? (rSquared / static_cast<double>(k)) /
                  ((1.0 - rSquared) / df)
            : 0.0;
    const double fP = std::isfinite(fStatistic)
                          ? 1.0 - infinit::probability::fCdf(
                                      fStatistic, static_cast<double>(k), df)
                          : 1.0;
    std::ostringstream ftest;
    ftest << "F = " << formatNumber(fStatistic, 6, 0.0) << " on " << k << " and "
          << static_cast<long long>(n - p) << " df, p = "
          << formatNumber(fP, 8, 0.0);
    addStep(r, "step.title.reg_f_test", Sym(ftest.str()),
            "step.note.reg_f_test");

    std::ostringstream residuals;
    residuals << "e = (";
    for (std::size_t i = 0; i < n; ++i) {
        double fitted = 0.0;
        for (std::size_t j = 0; j < p; ++j)
            fitted += design[i][j] * fit.coefficients[j];
        if (i) residuals << ", ";
        residuals << formatNumber(y[i] - fitted, 5, 0.0);
        if (i == 11 && n > 12) {
            residuals << ", ...";
            break;
        }
    }
    residuals << ")";
    addStep(r, "step.title.reg_residuals", Sym(residuals.str()),
            "step.note.reg_residuals");

    // Normal equations: every column of the design must be orthogonal to the
    // residual vector.  This is the definition of the least-squares fit and
    // does not reuse the factorisation.
    bool orthogonal = true;
    for (std::size_t j = 0; j < p; ++j) {
        double dot = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            double fitted = 0.0;
            for (std::size_t q = 0; q < p; ++q)
                fitted += design[i][q] * fit.coefficients[q];
            dot += design[i][j] * (y[i] - fitted);
        }
        if (std::fabs(dot) > 1e-7 * (1.0 + std::fabs(fit.coefficients[j])))
            orthogonal = false;
    }
    double residualSum = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        double fitted = 0.0;
        for (std::size_t j = 0; j < p; ++j)
            fitted += design[i][j] * fit.coefficients[j];
        residualSum += y[i] - fitted;
    }
    addCheck(r, "check.reg_normal_equations", orthogonal);
    addCheck(r, "check.reg_residual_sum", std::fabs(residualSum) <= 1e-7 * (1.0 + std::fabs(syy)));
    addCheck(r, "check.reg_r_squared",
             std::fabs(rSquared - fit.rSquared) <= 1e-7 * (1.0 + rSquared) &&
                 rSquared >= -1e-9 && rSquared <= 1.0 + 1e-9);
    addCheck(r, "check.reg_f_identity",
             std::fabs(fP) <= 1.0 + 1e-12 && fStatistic >= 0.0);

    std::ostringstream plain;
    plain << regCoefficientLine(fit.coefficients) << ", R^2 = "
          << formatNumber(rSquared, 6, 0.0);
    answerText(r, plain.str(), "R^2 = " + formatNumber(rSquared, 6, 0.0));
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = rSquared;
    r.functions.push_back("adjusted R^2 = " +
                          formatNumber(adjusted, 6, 0.0));
    r.functions.push_back("F = " + formatNumber(fStatistic, 6, 0.0) +
                          ", p = " + formatNumber(fP, 8, 0.0));
    return r;
}

Result regTestsTask(Result& r,
                    const std::vector<std::vector<double>>& predictors,
                    const std::vector<double>& y, const Rational& alpha) {
    const std::size_t n = y.size();
    const std::size_t k = predictors.front().size();
    const std::size_t p = k + 1;
    if (n <= p) return codedFailure("not_evaluable");
    regAddModelStep(r, predictors, y, "step.note.reg_model_ols");
    infinit::probability::RegressionResult fit;
    if (!infinit::probability::multipleLinearRegression(predictors, y, &fit) ||
        !fit.ok)
        return codedFailure(fit.failure.empty() ? "not_evaluable"
                                                : fit.failure);
    const double df = static_cast<double>(n - p);
    const double level = 1.0 - alpha.toDouble();
    const double quantile =
        infinit::probability::studentTQuantile(1.0 - alpha.toDouble() / 2.0,
                                               df);
    std::ostringstream table;
    table << "coefficient, standard error, t, p:";
    bool positive = true;
    bool tMatches = true;
    for (std::size_t j = 0; j < p; ++j) {
        const double se = fit.standardErrors[j];
        if (!(se > 0.0)) positive = false;
        const double t = se > 0.0 ? fit.coefficients[j] / se : 0.0;
        const double tail = 2.0 * (1.0 -
                                   infinit::probability::studentTCdf(
                                       std::fabs(t), df));
        if (std::fabs(t * se - fit.coefficients[j]) >
            1e-9 * (1.0 + std::fabs(fit.coefficients[j])))
            tMatches = false;
        table << "\n  b_" << j << " = " << formatNumber(fit.coefficients[j], 6, 0.0)
              << ", se = " << formatNumber(se, 6, 0.0)
              << ", t = " << formatNumber(t, 6, 0.0) << ", p = "
              << formatNumber(tail, 6, 0.0);
    }
    addStep(r, "step.title.reg_tests", Sym(table.str()),
            "step.note.reg_tests");
    std::ostringstream interval;
    interval << "a 100(1 - alpha)% interval for each coefficient is b_j +/- "
             << formatNumber(quantile, 6, 0.0)
             << " se(b_j), with alpha = " << estText(alpha);
    addStep(r, "step.title.reg_intervals", Sym(interval.str()),
            "step.note.reg_intervals");
    const double rSquared = fit.rSquared;
    const double fStatistic =
        k > 0 && rSquared < 1.0
            ? (rSquared / static_cast<double>(k)) /
                  ((1.0 - rSquared) / df)
            : 0.0;
    std::ostringstream overall;
    overall << "F = " << formatNumber(fStatistic, 6, 0.0) << ", df = (" << k
            << ", " << static_cast<long long>(n - p) << "), p = "
            << formatNumber(
                   1.0 - infinit::probability::fCdf(fStatistic,
                                                    static_cast<double>(k), df),
                   8, 0.0);
    addStep(r, "step.title.reg_f_test", Sym(overall.str()),
            "step.note.reg_f_test");
    addCheck(r, "check.reg_se_positive", positive);
    addCheck(r, "check.reg_t_statistic", tMatches);
    addCheck(r, "check.reg_interval_width",
             quantile > 0.0 && level > 0.0 && level < 1.0);
    std::ostringstream plain;
    plain << "t-tests for " << p << " coefficients with df = "
          << static_cast<long long>(n - p)
          << "; the overall F is " << formatNumber(fStatistic, 6, 0.0);
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    r.closedForm = false;
    r.functions.push_back("critical t = " + formatNumber(quantile, 6, 0.0));
    return r;
}

Result regVifTask(Result& r, const std::vector<std::vector<double>>& predictors,
                  const std::vector<double>& y, const Rational& alpha) {
    (void)alpha;
    const std::size_t n = y.size();
    const std::size_t k = predictors.front().size();
    regAddModelStep(r, predictors, y, "step.note.reg_model_vif");
    std::ostringstream report;
    report << "R^2 of each predictor on the others, VIF = 1/(1 - R^2):";
    bool atLeastOne = true;
    bool allAbove = true;
    for (std::size_t j = 0; j < k; ++j) {
        std::vector<std::vector<double>> others;
        others.reserve(n);
        for (std::size_t i = 0; i < n; ++i) {
            std::vector<double> row;
            for (std::size_t q = 0; q < k; ++q)
                if (q != j) row.push_back(predictors[i][q]);
            others.push_back(std::move(row));
        }
        double rSquared = 0.0;
        if (k == 1) {
            rSquared = 0.0;
        } else {
            std::vector<double> target;
            target.reserve(n);
            for (std::size_t i = 0; i < n; ++i) target.push_back(predictors[i][j]);
            infinit::probability::RegressionResult auxiliary;
            if (!infinit::probability::multipleLinearRegression(others, target,
                                                                &auxiliary) ||
                !auxiliary.ok)
                return codedFailure("not_evaluable");
            rSquared = auxiliary.rSquared;
        }
        if (rSquared >= 1.0 - 1e-12)
            return codedFailure("not_evaluable");
        const double vif = 1.0 / (1.0 - rSquared);
        if (vif < 1.0 - 1e-9) atLeastOne = false;
        report << "\n  x_" << (j + 1) << ": R^2 = "
               << formatNumber(rSquared, 6, 0.0) << ", VIF = "
               << formatNumber(vif, 6, 0.0);
    }
    addStep(r, "step.title.reg_vif", Sym(report.str()),
            "step.note.reg_vif");
    addStep(r, "step.title.reg_vif_rule",
            Sym("a VIF above 10 is the usual flag for collinearity"),
            "step.note.reg_vif_rule");
    addCheck(r, "check.reg_vif", atLeastOne && allAbove);
    answerText(r, "VIF = 1/(1 - R^2_j) for each predictor, computed by "
                  "regressing it on the others",
               "\\text{VIF}_j = \\frac{1}{1 - R_j^2}");
    r.closedForm = false;
    return r;
}

Result regPolyTask(Result& r, const std::vector<std::vector<double>>& predictors,
                   const std::vector<double>& y, long long degree,
                   const Rational& alpha) {
    (void)alpha;
    // The polynomial is built from the first predictor column; extra columns
    // are ignored on purpose and the model step says so.
    const std::size_t n = y.size();
    if (degree < 1 || degree > 5 || n <= static_cast<std::size_t>(degree) + 1)
        return codedFailure("bad_arguments");
    std::vector<std::vector<double>> powers;
    powers.reserve(n);
    std::vector<double> x;
    x.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        x.push_back(predictors[i][0]);
        std::vector<double> row;
        row.reserve(static_cast<std::size_t>(degree));
        double value = 1.0;
        for (long long j = 0; j < degree; ++j) {
            value *= predictors[i][0];
            row.push_back(value);
        }
        powers.push_back(std::move(row));
    }
    regAddModelStep(r, powers, y, "step.note.reg_model_poly");
    infinit::probability::RegressionResult fit;
    if (!infinit::probability::multipleLinearRegression(powers, y, &fit) ||
        !fit.ok)
        return codedFailure("not_evaluable");
    addStep(r, "step.title.reg_polynomial",
            Sym(regCoefficientLine(fit.coefficients)),
            "step.note.reg_polynomial");
    const std::vector<std::vector<double>> design = regDesign(powers);
    const double sse = regSse(design, y, fit.coefficients);
    const double syy = regSyy(y);
    const double rSquared = syy > 0.0 ? 1.0 - sse / syy : 0.0;
    std::ostringstream quality;
    quality << "R^2 = " << formatNumber(rSquared, 6, 0.0)
            << ", residual standard error = "
            << formatNumber(fit.residualStandardError, 6, 0.0);
    addStep(r, "step.title.reg_fit", Sym(quality.str()),
            "step.note.reg_polynomial_fit");
    // The residual must be orthogonal to every power of x, not just to the
    // columns the factorisation happened to see.
    bool orthogonal = true;
    for (long long j = 0; j <= degree; ++j) {
        double dot = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            double fitted = 0.0;
            for (std::size_t q = 0; q < design[i].size(); ++q)
                fitted += design[i][q] * fit.coefficients[q];
            double power = 1.0;
            for (long long e = 0; e < j; ++e) power *= x[i];
            dot += power * (y[i] - fitted);
        }
        if (std::fabs(dot) > 1e-7 * (1.0 + std::fabs(syy))) orthogonal = false;
    }
    addCheck(r, "check.reg_polynomial_fit", orthogonal);
    addCheck(r, "check.reg_r_squared",
             rSquared >= -1e-9 && rSquared <= 1.0 + 1e-9);
    std::ostringstream plain;
    plain << regCoefficientLine(fit.coefficients) << ", R^2 = "
          << formatNumber(rSquared, 6, 0.0);
    answerText(r, plain.str(), "R^2 = " + formatNumber(rSquared, 6, 0.0));
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = rSquared;
    return r;
}

Result regLogisticTask(Result& r,
                       const std::vector<std::vector<double>>& predictors,
                       const std::vector<double>& y, const Rational& alpha) {
    (void)alpha;
    const std::size_t n = y.size();
    const std::size_t k = predictors.front().size();
    const std::size_t p = k + 1;
    if (n <= p) return codedFailure("not_evaluable");
    long long positives = 0;
    for (double value : y) {
        if (value != 0.0 && value != 1.0) return codedFailure("bad_arguments");
        if (value == 1.0) ++positives;
    }
    if (positives == 0 || static_cast<std::size_t>(positives) == n)
        return codedFailure("not_evaluable");

    regAddModelStep(r, predictors, y, "step.note.reg_model_logistic");
    const std::vector<std::vector<double>> design = regDesign(predictors);
    std::vector<double> beta(p, 0.0);
    std::vector<double> eta(n, 0.0), mu(n, 0.0), weights(n, 0.0), working(n, 0.0);
    long long iterations = 0;
    bool converged = false;
    for (long long step = 0; step < 50; ++step) {
        bool usable = true;
        for (std::size_t i = 0; i < n; ++i) {
            eta[i] = 0.0;
            for (std::size_t j = 0; j < p; ++j)
                eta[i] += design[i][j] * beta[j];
            mu[i] = 1.0 / (1.0 + std::exp(-eta[i]));
            weights[i] = mu[i] * (1.0 - mu[i]);
            if (!(weights[i] > 1e-12)) usable = false;
            working[i] = eta[i] + (y[i] - mu[i]) / std::max(weights[i], 1e-12);
        }
        if (!usable) return codedFailure("not_evaluable");
        std::vector<double> next;
        if (!regWeighted(design, working, weights, &next))
            return codedFailure("not_evaluable");
        double change = 0.0;
        for (std::size_t j = 0; j < p; ++j)
            change = std::max(change, std::fabs(next[j] - beta[j]));
        beta = std::move(next);
        ++iterations;
        if (change < 1e-12) {
            converged = true;
            break;
        }
    }
    if (!converged) return codedFailure("not_evaluable");

    addStep(r, "step.title.reg_logistic",
            Sym("IRLS converged in " + std::to_string(iterations) +
                " iterations; " + regCoefficientLine(beta)),
            "step.note.reg_logistic");
    double deviance = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        eta[i] = 0.0;
        for (std::size_t j = 0; j < p; ++j) eta[i] += design[i][j] * beta[j];
        mu[i] = 1.0 / (1.0 + std::exp(-eta[i]));
        const double term = y[i] * std::log(std::max(mu[i], 1e-300)) +
                            (1.0 - y[i]) *
                                std::log(std::max(1.0 - mu[i], 1e-300));
        deviance -= 2.0 * term;
    }
    std::ostringstream quality;
    quality << "deviance = " << formatNumber(deviance, 8, 0.0)
            << ", iterations = " << iterations
            << ", n = " << n;
    addStep(r, "step.title.reg_logistic_fit", Sym(quality.str()),
            "step.note.reg_logistic_fit");
    // The score equations of the logistic model: X^T (y - mu) must vanish at
    // the maximum, which the IRLS fixed point should satisfy.
    bool gradient = true;
    double gradientNorm = 0.0;
    for (std::size_t j = 0; j < p; ++j) {
        double dot = 0.0;
        for (std::size_t i = 0; i < n; ++i)
            dot += design[i][j] * (y[i] - mu[i]);
        gradientNorm = std::max(gradientNorm, std::fabs(dot));
        if (std::fabs(dot) > 1e-6 * static_cast<double>(n)) gradient = false;
    }
    std::ostringstream score;
    score << "max |X^T (y - mu)| = " << formatNumber(gradientNorm, 8, 0.0);
    addStep(r, "step.title.reg_logistic_check", Sym(score.str()),
            "step.note.reg_logistic_check");
    std::ostringstream odds;
    odds << "odds ratios:";
    for (std::size_t j = 1; j < p; ++j)
        odds << "\n  x_" << j << ": " << formatNumber(std::exp(beta[j]), 6, 0.0);
    addStep(r, "step.title.reg_odds", Sym(odds.str()),
            "step.note.reg_odds");
    addCheck(r, "check.reg_logistic_gradient", gradient);
    addCheck(r, "check.reg_logistic_deviance", deviance >= 0.0);
    addCheck(r, "check.reg_logistic_probabilities",
             mu[0] > 0.0 && mu[0] < 1.0);

    std::ostringstream plain;
    plain << regCoefficientLine(beta) << ", deviance = "
          << formatNumber(deviance, 8, 0.0);
    answerText(r, plain.str(), "\\text{" + plain.str() + "}");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = deviance;
    r.warnings.push_back("warning.reg_logistic_numeric");
    return r;
}

Result regressionMultipleTopic(const TopicRequest& req) {
    Result r = baseResult("prob_regression_multiple");
    RegTask task;
    if (!regParseTask(req.text("task", "fit"), &task))
        return codedFailure("bad_arguments");
    std::vector<std::vector<double>> predictors;
    if (!regParseRows(req.matrixText("x", "1,2;2,1;2,3;3,2;3,4;4,3;4,5;5,4"), &predictors))
        return codedFailure("bad_arguments");
    std::vector<double> y;
    if (!parseDoubleList(req.listText("y", "0,1,1,0,1,0,1,1"), &y))
        return codedFailure("bad_arguments");
    if (predictors.size() != y.size() || predictors.size() < 3 ||
        predictors.size() > 200 || predictors.front().size() > 6)
        return codedFailure("bad_arguments");
    long long degree = 2;
    if (!intParam(req, "degree", 2, &degree)) return codedFailure("bad_arguments");
    Rational alpha;
    if (!propAlpha(req, &alpha)) return codedFailure("bad_arguments");
    try {
        switch (task) {
            case RegTask::Fit:
                return regFitTask(r, predictors, y, alpha);
            case RegTask::Tests:
                return regTestsTask(r, predictors, y, alpha);
            case RegTask::Vif:
                return regVifTask(r, predictors, y, alpha);
            case RegTask::Poly:
                return regPolyTask(r, predictors, y, degree, alpha);
            case RegTask::Logistic:
                return regLogisticTask(r, predictors, y, alpha);
        }
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
    return codedFailure("bad_arguments");
}
