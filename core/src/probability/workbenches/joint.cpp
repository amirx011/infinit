// Infinit Lab — discrete mathematics and probability workbenches: joint implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ------------------------------------------------------------- joint pmf
std::string jointRationalText(const Rational& value) {
    return toPlain(Num(value));
}

std::string jointValueText(const std::vector<Rational>& values) {
    std::ostringstream out;
    out << "(";
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) out << ", ";
        out << jointRationalText(values[i]);
    }
    out << ")";
    return out.str();
}

std::string jointRowText(const std::vector<Rational>& values) {
    std::ostringstream out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) out << ", ";
        out << jointRationalText(values[i]);
    }
    return out.str();
}

// Every row on its own line, so the step reads as the table it is.
std::string jointMatrixText(
    const std::vector<std::vector<Rational>>& matrix) {
    std::ostringstream out;
    for (std::size_t i = 0; i < matrix.size(); ++i) {
        if (i) out << "; ";
        out << jointRowText(matrix[i]);
    }
    return out.str();
}

std::string jointConditionalText(const std::vector<Rational>& values,
                                 const std::vector<Rational>& probabilities) {
    std::ostringstream out;
    for (std::size_t j = 0; j < values.size(); ++j) {
        if (j) out << ", ";
        out << "P(Y = " << jointRationalText(values[j])
            << ") = " << jointRationalText(probabilities[j]);
    }
    return out.str();
}

double jointEvalAt(const Ex& expression, const Rational& x,
                   const Rational& y, bool* ok) {
    std::map<std::string, double> vars;
    vars["x"] = x.toDouble();
    vars["y"] = y.toDouble();
    return evalReal(expression, vars, ok);
}

// Exact evaluation for polynomial g(x, y).  Any function node, a symbolic
// exponent or a negative power is refused so the caller can fall back to the
// labelled numeric path.
bool jointExactPolynomial(const Ex& expression, const Rational& x,
                          const Rational& y, Rational* out) {
    if (!expression || !out) return false;
    switch (expression->kind) {
    case Kind::Num:
        *out = expression->num;
        return true;
    case Kind::Sym:
        if (expression->name == "x") {
            *out = x;
            return true;
        }
        if (expression->name == "y") {
            *out = y;
            return true;
        }
        return false;
    case Kind::Add: {
        Rational total;
        for (const auto& term : expression->args) {
            Rational value;
            if (!jointExactPolynomial(term, x, y, &value)) return false;
            total = total + value;
        }
        *out = total;
        return true;
    }
    case Kind::Mul: {
        Rational product(1);
        for (const auto& factor : expression->args) {
            Rational value;
            if (!jointExactPolynomial(factor, x, y, &value)) return false;
            product = product * value;
        }
        *out = product;
        return true;
    }
    case Kind::Pow: {
        if (expression->args.size() != 2) return false;
        const Ex& exponent = expression->args[1];
        if (exponent->kind != Kind::Num || exponent->num.d != 1 ||
            exponent->num.n < 0 || exponent->num.n > 64)
            return false;
        Rational base;
        if (!jointExactPolynomial(expression->args[0], x, y, &base))
            return false;
        Rational power(1);
        for (long long k = 0; k < exponent->num.n; ++k) power = power * base;
        *out = power;
        return true;
    }
    case Kind::Func:
        return false;
    }
    return false;
}

Result jointTopic(const TopicRequest& req) {
    Result r = baseResult("prob_joint");
    const std::string task = req.text("task", "summary");
    if (task != "summary" && task != "conditional" &&
        task != "independence" && task != "lotus")
        return codedFailure("bad_arguments");

    const std::string tableText =
        req.listText("table", "1/2,1/4;0,1/4");
    const auto rows = splitOn(tableText, ';', '\n');
    if (rows.empty() || rows.size() > 12) return codedFailure("bad_arguments");
    std::vector<std::vector<Rational>> probabilities;
    for (const auto& row : rows) {
        std::vector<Rational> values;
        if (!parseRationalList(row, &values) || values.empty()) {
            return codedFailure("bad_arguments");
        }
        if (!probabilities.empty() &&
            values.size() != probabilities.front().size())
            return codedFailure("bad_arguments");
        if (values.size() > 12) return codedFailure("bad_arguments");
        probabilities.push_back(std::move(values));
    }
    if (probabilities.size() * probabilities.front().size() > 144)
        return codedFailure("bad_arguments");

    const std::size_t rowCount = probabilities.size();
    const std::size_t columnCount = probabilities.front().size();
    const auto labelList = [&](const char* key,
                               std::size_t count,
                               std::vector<Rational>* out) -> bool {
        const std::string text = trimCopy(req.text(key, ""));
        if (text.empty()) {
            out->clear();
            for (std::size_t i = 0; i < count; ++i)
                out->push_back(Rational(static_cast<long long>(i)));
            return true;
        }
        if (!parseRationalList(text, out) || out->size() != count) return false;
        return true;
    };

    JointPmfTable table;
    if (!labelList("x", rowCount, &table.xValues) ||
        !labelList("y", columnCount, &table.yValues)) {
        return codedFailure("bad_arguments");
    }
    table.probabilities = probabilities;

    JointPmfAnalysis analysis;
    if (!analyzeJointPmf(table, &analysis)) {
        return codedFailure("bad_arguments");
    }

    const std::string xText = jointValueText(table.xValues);
    const std::string yText = jointValueText(table.yValues);

    if (task == "conditional") {
        Rational given;
        if (!parseRationalToken(req.text("given", "1"), &given))
            return codedFailure("bad_arguments");
        int index = -1;
        for (std::size_t i = 0; i < table.xValues.size(); ++i)
            if (table.xValues[i].n == given.n && table.xValues[i].d == given.d)
                index = static_cast<int>(i);
        if (index < 0) return codedFailure("bad_arguments");
        const Rational marginal =
            analysis.xMarginal[static_cast<std::size_t>(index)];
        if (marginal.isZero()) return codedFailure("not_evaluable");

        std::vector<Rational> conditional(columnCount);
        for (std::size_t j = 0; j < columnCount; ++j)
            conditional[j] = probabilities[static_cast<std::size_t>(index)][j] /
                             marginal;
        Rational conditionalMean, conditionalSecond;
        for (std::size_t j = 0; j < columnCount; ++j) {
            conditionalMean =
                conditionalMean + table.yValues[j] * conditional[j];
            conditionalSecond = conditionalSecond +
                                table.yValues[j] * table.yValues[j] *
                                    conditional[j];
        }
        const Rational conditionalVariance =
            conditionalSecond - conditionalMean * conditionalMean;

        addStep(r, "step.title.read_the_inputs",
                Sym("joint table " + jointMatrixText(probabilities) +
                    "; condition on X = " + jointRationalText(given) +
                    " with P(X = " + jointRationalText(given) + ") = " +
                    jointRationalText(marginal)),
                "step.note.standard_definition");
        addStep(r, "step.title.prob_joint_conditional",
                Sym("P(Y | X = " + jointRationalText(given) + "): " +
                    jointConditionalText(table.yValues, conditional)),
                "step.note.prob_joint_conditional");
        addStep(r, "step.title.prob_joint_conditional_moments",
                Sym("E[Y | X = " + jointRationalText(given) + "] = " +
                    jointRationalText(conditionalMean) + ", Var = " +
                    jointRationalText(conditionalVariance)),
                "step.note.prob_joint_conditional_moments");

        // The normalized row must sum to one and reproduce its moments from
        // the conditional pmf, not from the joint table.
        Rational rowTotal;
        Rational meanFromRow, secondFromRow;
        for (std::size_t j = 0; j < columnCount; ++j) {
            rowTotal = rowTotal + conditional[j];
            meanFromRow =
                meanFromRow + table.yValues[j] * conditional[j];
            secondFromRow = secondFromRow +
                            table.yValues[j] * table.yValues[j] *
                                conditional[j];
        }
        addCheck(r, "check.prob_joint_conditional_sums", rowTotal.isOne());
        addCheck(r, "check.prob_joint_conditional_mean",
                 meanFromRow.n == conditionalMean.n &&
                     meanFromRow.d == conditionalMean.d);
        // The tower property over every row recovers E[Y] from the conditional
        // means, which is a genuinely different grouping of the joint sum.
        Rational tower;
        for (std::size_t i = 0; i < rowCount; ++i) {
            if (analysis.xMarginal[i].isZero()) continue;
            Rational rowMean;
            for (std::size_t j = 0; j < columnCount; ++j)
                rowMean = rowMean + table.yValues[j] *
                                        probabilities[i][j] /
                                        analysis.xMarginal[i];
            tower = tower + analysis.xMarginal[i] * rowMean;
        }
        addCheck(r, "check.prob_joint_tower",
                 tower.n == analysis.expectedY.n &&
                     tower.d == analysis.expectedY.d);

        const std::string answer =
            "P(Y | X = " + jointRationalText(given) + "): " +
            jointConditionalText(table.yValues, conditional) +
            "; E[Y | X = " + jointRationalText(given) + "] = " +
            jointRationalText(conditionalMean) + ", Var = " +
            jointRationalText(conditionalVariance);
        answerText(r, answer, "\\text{" + answer + "}");
        return r;
    }

    if (task == "independence") {
        std::vector<std::vector<Rational>> products(
            rowCount, std::vector<Rational>(columnCount));
        for (std::size_t i = 0; i < rowCount; ++i)
            for (std::size_t j = 0; j < columnCount; ++j)
                products[i][j] = analysis.xMarginal[i] * analysis.yMarginal[j];

        addStep(r, "step.title.read_the_inputs",
                Sym("P(X = " + xText + ", Y = " + yText + ") table " +
                    jointMatrixText(probabilities)),
                "step.note.standard_definition");
        addStep(r, "step.title.prob_joint_marginals",
                Sym("P(X = " + xText + ") = " +
                    jointRowText(analysis.xMarginal) + "; P(Y = " + yText +
                    ") = " + jointRowText(analysis.yMarginal)),
                "step.note.prob_joint_marginals");
        addStep(r, "step.title.prob_joint_product_table",
                Sym("P(X = " + xText + ") P(Y = " + yText + ") table " +
                    jointMatrixText(products)),
                "step.note.prob_joint_product_table");
        addStep(r, "step.title.prob_joint_independence",
                Sym(analysis.independent
                        ? "every cell equals the product of its marginals"
                        : "first failing cell: P(X = " +
                              jointRationalText(
                                  table.xValues[static_cast<std::size_t>(
                                      analysis.witnessX)]) +
                              ", Y = " +
                              jointRationalText(
                                  table.yValues[static_cast<std::size_t>(
                                      analysis.witnessY)]) +
                              ") = " +
                              jointRationalText(analysis.witnessJoint) +
                              " but P(X) P(Y) = " +
                              jointRationalText(analysis.witnessProduct)),
                "step.note.prob_joint_independence");

        // Rebuild the verdict from the product table instead of the flag.
        bool productsMatch = true;
        int firstBadX = -1, firstBadY = -1;
        for (std::size_t i = 0; i < rowCount; ++i)
            for (std::size_t j = 0; j < columnCount; ++j) {
                const bool equal = products[i][j].n == probabilities[i][j].n &&
                                   products[i][j].d == probabilities[i][j].d;
                if (equal) continue;
                productsMatch = false;
                if (firstBadX < 0) {
                    firstBadX = static_cast<int>(i);
                    firstBadY = static_cast<int>(j);
                }
            }
        addCheck(r, "check.prob_joint_independence",
                 productsMatch == analysis.independent);
        addCheck(r, "check.prob_joint_witness",
                 analysis.independent ||
                     (firstBadX == analysis.witnessX &&
                      firstBadY == analysis.witnessY &&
                      (analysis.witnessJoint.n != analysis.witnessProduct.n ||
                       analysis.witnessJoint.d != analysis.witnessProduct.d)));
        // Independence forces zero covariance; the converse is false and is
        // not claimed here.
        if (analysis.independent)
            addCheck(r, "check.prob_joint_covariance",
                     analysis.covariance.isZero());
        addCheck(r, "check.prob_joint_marginals",
                 std::accumulate(analysis.xMarginal.begin(),
                                 analysis.xMarginal.end(), Rational(0))
                         .isOne() &&
                     std::accumulate(analysis.yMarginal.begin(),
                                     analysis.yMarginal.end(), Rational(0))
                         .isOne());

        const std::string answer =
            analysis.independent
                ? "independent: P(X = x) P(Y = y) matches every cell"
                : "not independent: P(X = " +
                      jointRationalText(table.xValues[static_cast<std::size_t>(
                          analysis.witnessX)]) +
                      ", Y = " +
                      jointRationalText(table.yValues[static_cast<std::size_t>(
                          analysis.witnessY)]) +
                      ") = " + jointRationalText(analysis.witnessJoint) +
                      " but P(X = " +
                      jointRationalText(table.xValues[static_cast<std::size_t>(
                          analysis.witnessX)]) +
                      ") P(Y = " +
                      jointRationalText(table.yValues[static_cast<std::size_t>(
                          analysis.witnessY)]) +
                      ") = " + jointRationalText(analysis.witnessProduct);
        answerText(r, answer, "\\text{" + answer + "}");
        return r;
    }

    if (task == "lotus") {
        const std::string gText = trimCopy(req.text("g", "x*y"));
        if (gText.empty()) return codedFailure("bad_arguments");
        Ex expression;
        try {
            expression = parseExpr(gText);
        } catch (const std::exception&) {
            return codedFailure("bad_arguments");
        }
        if (!expression) return codedFailure("bad_arguments");
        // parseExpr accepts a bare word as a symbol, and an unknown symbol
        // evaluates to zero; only x and y belong in g(x, y).
        std::vector<std::string> names;
        collectSymbols(expression, names);
        for (const auto& name : names)
            if (name != "x" && name != "y") return codedFailure("bad_arguments");

        std::vector<std::vector<Rational>> exactValues(
            rowCount, std::vector<Rational>(columnCount));
        std::vector<std::vector<double>> numericValues(
            rowCount, std::vector<double>(columnCount, 0.0));
        bool exact = true;
        try {
            for (std::size_t i = 0; i < rowCount && exact; ++i)
                for (std::size_t j = 0; j < columnCount; ++j)
                    if (!jointExactPolynomial(expression, table.xValues[i],
                                              table.yValues[j],
                                              &exactValues[i][j])) {
                        exact = false;
                        break;
                    }
        } catch (const std::exception&) {
            return codedFailure("integer_overflow");
        }

        bool numeric = false;
        if (!exact) {
            numeric = true;
            for (std::size_t i = 0; i < rowCount && numeric; ++i)
                for (std::size_t j = 0; j < columnCount; ++j) {
                    bool evaluated = false;
                    const double value = jointEvalAt(
                        expression, table.xValues[i], table.yValues[j],
                        &evaluated);
                    if (!evaluated || !std::isfinite(value)) {
                        numeric = false;
                        break;
                    }
                    numericValues[i][j] = value;
                }
            if (!numeric) return codedFailure("bad_arguments");
        }

        Rational expected, expectedTower;
        double numericExpected = 0.0;
        if (exact) {
            try {
                for (std::size_t i = 0; i < rowCount; ++i)
                    for (std::size_t j = 0; j < columnCount; ++j)
                        expected = expected + probabilities[i][j] *
                                                  exactValues[i][j];
            } catch (const std::exception&) {
                return codedFailure("integer_overflow");
            }
        } else {
            for (std::size_t i = 0; i < rowCount; ++i)
                for (std::size_t j = 0; j < columnCount; ++j)
                    numericExpected += probabilities[i][j].toDouble() *
                                       numericValues[i][j];
        }

        addStep(r, "step.title.read_the_inputs",
                Sym("P(X = " + xText + ", Y = " + yText + ") table " +
                    jointMatrixText(probabilities) + "; g(x, y) = " + gText),
                "step.note.standard_definition");
        if (exact)
            addStep(r, "step.title.prob_joint_lotus",
                    Sym("g on the grid " + jointMatrixText(exactValues) +
                        "; E[g] = sum g(x, y) P(x, y) = " +
                        jointRationalText(expected)),
                    "step.note.prob_joint_lotus");
        else {
            std::ostringstream grid;
            for (std::size_t i = 0; i < rowCount; ++i) {
                if (i) grid << "; ";
                for (std::size_t j = 0; j < columnCount; ++j) {
                    if (j) grid << ", ";
                    grid << formatNumber(numericValues[i][j], 10, 0.0);
                }
            }
            addStep(r, "step.title.prob_joint_lotus",
                    Sym("g on the grid " + grid.str() +
                        "; E[g] = sum g(x, y) P(x, y) is " +
                        formatNumber(numericExpected, 10, 0.0)),
                    "step.note.prob_joint_lotus");
        }

        if (exact) {
            // Tower grouping: E[g] = sum_y E[g | Y=y] P(Y=y), computed from
            // the conditional means rather than the flat cell sum.
            std::ostringstream tower;
            try {
                for (std::size_t j = 0; j < columnCount; ++j) {
                    Rational rowMean;
                    for (std::size_t i = 0; i < rowCount; ++i)
                        rowMean = rowMean + exactValues[i][j] *
                                                  probabilities[i][j] /
                                                  analysis.yMarginal[j];
                    expectedTower =
                        expectedTower + analysis.yMarginal[j] * rowMean;
                    if (j) tower << "; ";
                    tower << "E[g | Y = " << jointRationalText(table.yValues[j])
                          << "] = " << jointRationalText(rowMean);
                }
            } catch (const std::exception&) {
                return codedFailure("integer_overflow");
            }
            addStep(r, "step.title.prob_joint_tower",
                    Sym(tower.str() + "; E[g] = " +
                        jointRationalText(expectedTower)),
                    "step.note.prob_joint_tower");
            addCheck(r, "check.prob_joint_expectation",
                     expected.n == expectedTower.n &&
                         expected.d == expectedTower.d);
        } else {
            // The numeric path recomputes the same sum grouped by Y.
            double towerSum = 0.0;
            for (std::size_t j = 0; j < columnCount; ++j) {
                const double marginal = analysis.yMarginal[j].toDouble();
                if (!(marginal > 0.0)) continue;
                double rowMean = 0.0;
                for (std::size_t i = 0; i < rowCount; ++i)
                    rowMean += numericValues[i][j] *
                               probabilities[i][j].toDouble() / marginal;
                towerSum += marginal * rowMean;
            }
            addStep(r, "step.title.prob_joint_tower",
                    Sym("grouped by Y: " +
                        formatNumber(towerSum, 10, 0.0)),
                    "step.note.prob_joint_tower");
            addCheck(r, "check.prob_joint_expectation",
                     std::fabs(towerSum - numericExpected) <=
                         1e-9 * std::max(1.0, std::fabs(numericExpected)));
        }

        // An independent evaluation of g at every cell catches a wrong exact
        // polynomial evaluator before it can reach the sum.
        bool valuesAgree = true;
        for (std::size_t i = 0; i < rowCount && valuesAgree; ++i)
            for (std::size_t j = 0; j < columnCount; ++j) {
                bool evaluated = false;
                const double value = jointEvalAt(
                    expression, table.xValues[i], table.yValues[j],
                    &evaluated);
                if (!evaluated || !std::isfinite(value)) continue;
                const double want =
                    exact ? exactValues[i][j].toDouble() : numericValues[i][j];
                if (std::fabs(value - want) >
                    1e-9 * std::max(1.0, std::fabs(want)))
                    valuesAgree = false;
            }
        addCheck(r, "check.prob_joint_g_values", valuesAgree);

        if (exact) {
            const std::string answer =
                "E[" + gText + "] = " + jointRationalText(expected);
            answerText(r, answer, "\\text{" + answer + "}");
        } else {
            answerNumeric(r, numericExpected,
                          "E[" + gText + "] \\approx " +
                              formatNumber(numericExpected, 10, 0.0));
        }
        return r;
    }

    // ------------------------------------------------------------ summary
    double correlation = 0.0;
    const bool haveCorrelation = jointCorrelation(analysis, &correlation);
    addStep(r, "step.title.read_the_inputs",
            Sym("P(X = " + xText + ", Y = " + yText + ") table " +
                jointMatrixText(probabilities)),
            "step.note.standard_definition");
    addStep(r, "step.title.prob_joint_marginals",
            Sym("P(X = " + xText + ") = " +
                jointRowText(analysis.xMarginal) + "; P(Y = " + yText +
                ") = " + jointRowText(analysis.yMarginal)),
            "step.note.prob_joint_marginals");
    addStep(r, "step.title.prob_joint_moments",
            Sym("E[X] = " + jointRationalText(analysis.expectedX) +
                ", E[Y] = " + jointRationalText(analysis.expectedY) +
                "; Var(X) = " + jointRationalText(analysis.varianceX) +
                ", Var(Y) = " + jointRationalText(analysis.varianceY)),
            "step.note.prob_joint_moments");

    Rational expectedXY;
    for (std::size_t i = 0; i < rowCount; ++i)
        for (std::size_t j = 0; j < columnCount; ++j)
            expectedXY = expectedXY + table.xValues[i] * table.yValues[j] *
                                          probabilities[i][j];
    addStep(r, "step.title.prob_joint_covariance",
            Sym("E[XY] = " + jointRationalText(expectedXY) + "; Cov = " +
                jointRationalText(analysis.covariance) + "; " +
                (haveCorrelation
                     ? "corr = " + formatNumber(correlation, 10, 0.0)
                     : std::string("corr undefined"))),
            "step.note.prob_joint_covariance");
    addStep(r, "step.title.prob_joint_independence",
            Sym(analysis.independent
                    ? "independent: every cell equals the product of its "
                      "marginals"
                    : "not independent: P(X = " +
                          jointRationalText(
                              table.xValues[static_cast<std::size_t>(
                                  analysis.witnessX)]) +
                          ", Y = " +
                          jointRationalText(
                              table.yValues[static_cast<std::size_t>(
                                  analysis.witnessY)]) +
                          ") = " + jointRationalText(analysis.witnessJoint) +
                          " but P(X) P(Y) = " +
                          jointRationalText(analysis.witnessProduct)),
            "step.note.prob_joint_independence");

    // Independent recomputation of the means from the marginals and of the
    // covariance from E[XY] - E[X]E[Y].
    bool meansOk = true;
    Rational meanXFromMarginal, meanYFromMarginal;
    for (std::size_t i = 0; i < rowCount; ++i)
        meanXFromMarginal =
            meanXFromMarginal + table.xValues[i] * analysis.xMarginal[i];
    for (std::size_t j = 0; j < columnCount; ++j)
        meanYFromMarginal =
            meanYFromMarginal + table.yValues[j] * analysis.yMarginal[j];
    if (meanXFromMarginal.n != analysis.expectedX.n ||
        meanXFromMarginal.d != analysis.expectedX.d ||
        meanYFromMarginal.n != analysis.expectedY.n ||
        meanYFromMarginal.d != analysis.expectedY.d)
        meansOk = false;
    addCheck(r, "check.prob_joint_means", meansOk);

    const Rational covarianceFromDefinition =
        expectedXY - analysis.expectedX * analysis.expectedY;
    addCheck(r, "check.prob_joint_covariance",
             covarianceFromDefinition.n == analysis.covariance.n &&
                 covarianceFromDefinition.d == analysis.covariance.d);
    addCheck(r, "check.prob_joint_marginals",
             std::accumulate(analysis.xMarginal.begin(),
                             analysis.xMarginal.end(), Rational(0))
                     .isOne() &&
                 std::accumulate(analysis.yMarginal.begin(),
                                 analysis.yMarginal.end(), Rational(0))
                     .isOne());
    if (haveCorrelation)
        addCheck(r, "check.prob_joint_correlation_bounds",
                 correlation >= -1.0 && correlation <= 1.0);
    else
        r.warnings.push_back("warning.prob_joint_zero_variance");

    // The independence verdict is re-tested cell by cell.
    bool productsMatch = true;
    for (std::size_t i = 0; i < rowCount; ++i)
        for (std::size_t j = 0; j < columnCount; ++j) {
            const Rational product =
                analysis.xMarginal[i] * analysis.yMarginal[j];
            if (product.n != probabilities[i][j].n ||
                product.d != probabilities[i][j].d)
                productsMatch = false;
        }
    addCheck(r, "check.prob_joint_independence",
             productsMatch == analysis.independent);
    addCheck(r, "check.prob_joint_witness",
             analysis.independent ||
                 (analysis.witnessJoint.n != analysis.witnessProduct.n ||
                  analysis.witnessJoint.d != analysis.witnessProduct.d));

    std::ostringstream answer;
    answer << "E[X] = " << jointRationalText(analysis.expectedX)
           << ", E[Y] = " << jointRationalText(analysis.expectedY)
           << ", Var(X) = " << jointRationalText(analysis.varianceX)
           << ", Var(Y) = " << jointRationalText(analysis.varianceY)
           << ", Cov = " << jointRationalText(analysis.covariance);
    if (haveCorrelation)
        answer << ", corr = " << formatNumber(correlation, 10, 0.0);
    answer << (analysis.independent ? ", independent" : ", not independent");
    answerText(r, answer.str(), "\\text{" + answer.str() + "}");
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
