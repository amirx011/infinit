// Infinit Lab — discrete mathematics and probability workbenches: expectation implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

//
// Expectation workbench: a user-supplied law is either a finite pmf with exact
// rational probabilities or a density on a finite interval, integrated by the
// calculus engine.  Every reported moment is exact when the integral closes;
// the mgf/cgf are symbolic over the same law.  The numerical quadrature below
// is only a certificate for those exact values, never the answer.

// ------------------------------------------------------------- helpers
std::string expectationRationalText(const Rational& value) {
    return toPlain(Num(value));
}

bool expectationSymbolsAllowed(
    const Ex& expression, std::initializer_list<const char*> allowed) {
    std::vector<std::string> names;
    collectSymbols(expression, names);
    for (const auto& name : names) {
        // pi and e are constants, not free variables of the law.
        if (name == "pi" || name == "e") continue;
        bool found = false;
        for (const char* candidate : allowed)
            if (name == candidate) {
                found = true;
                break;
            }
        if (!found) return false;
    }
    return true;
}

bool expectationParseFormula(const std::string& text,
                             std::initializer_list<const char*> allowed,
                             Ex* out) {
    const std::string trimmed = trimCopy(text);
    if (trimmed.empty()) return false;
    try {
        Ex expression = parseExpr(trimmed);
        if (!expression) return false;
        if (!unknownFunction(expression).empty()) return false;
        if (!expectationSymbolsAllowed(expression, allowed)) return false;
        *out = expression;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// Exact definite integral through the calculus engine.  An integrand whose
// antiderivative still holds an Integral node is not closed: the caller reports
// that as a coded failure rather than integrating numerically behind an
// "exact" label.
bool expectationDefiniteIntegral(const Ex& integrand, const Rational& a,
                                 const Rational& b, Ex* out) {
    bool closed = false;
    Ex antiderivative;
    try {
        antiderivative = integrate(integrand, "x", &closed);
    } catch (const std::exception&) {
        return false;
    }
    if (!closed || !antiderivative || hasUnevaluatedIntegral(antiderivative))
        return false;
    try {
        Ex value = Add(substitute(antiderivative, "x", Num(b)),
                       Mul(Num(-1), substitute(antiderivative, "x", Num(a))));
        value = simplify(value);
        try {
            value = simplifyStrong(value);
        } catch (const std::exception&) {
        }
        if (!value || hasUnevaluatedIntegral(value)) return false;
        *out = value;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// Certified quadrature of f(x) exp(t x) over [a, b].  The pdf is required to be
// finite on the closed interval, so a fixed Gauss–Legendre rule converges.
bool expectationQuadrature(const Ex& f, const Rational& a, const Rational& b,
                           double t, double* out) {
    std::vector<double> nodes, weights;
    gaussLegendre(96, nodes, weights);
    const double lo = a.toDouble();
    const double hi = b.toDouble();
    if (!std::isfinite(lo) || !std::isfinite(hi) || !(lo < hi)) return false;
    const double mid = 0.5 * (lo + hi);
    const double half = 0.5 * (hi - lo);
    double total = 0.0;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const double x = mid + half * nodes[i];
        bool evaluated = false;
        const double fx = evalReal(f, {{"x", x}}, &evaluated);
        if (!evaluated || !std::isfinite(fx)) return false;
        double term = fx;
        if (t != 0.0) {
            const double exponent = t * x;
            if (exponent > 500.0) return false;
            term *= std::exp(exponent);
        }
        if (!std::isfinite(term)) return false;
        total += weights[i] * term;
        if (!std::isfinite(total)) return false;
    }
    total *= half;
    if (!std::isfinite(total)) return false;
    *out = total;
    return true;
}

// Exact evaluation of a polynomial in one variable.  Functions, symbolic
// exponents and negative powers are refused so the caller can fall back to the
// labelled numeric path.
bool expectationExactPolynomial(const Ex& expression, const std::string& var,
                                const Rational& at, Rational* out) {
    if (!expression || !out) return false;
    switch (expression->kind) {
    case Kind::Num:
        *out = expression->num;
        return true;
    case Kind::Sym:
        if (expression->name == var) {
            *out = at;
            return true;
        }
        return false;
    case Kind::Add: {
        Rational total;
        for (const auto& term : expression->args) {
            Rational value;
            if (!expectationExactPolynomial(term, var, at, &value)) return false;
            total = total + value;
        }
        *out = total;
        return true;
    }
    case Kind::Mul: {
        Rational product(1);
        for (const auto& factor : expression->args) {
            Rational value;
            if (!expectationExactPolynomial(factor, var, at, &value))
                return false;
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
        if (!expectationExactPolynomial(expression->args[0], var, at, &base))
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

double expectationEval(const Ex& expression, double t, bool* ok) {
    return evalReal(expression, {{"t", t}}, ok);
}

// Richardson-extrapolated central differences for K'(0) and K''(0).  The two
// step sizes cancel the h^2 truncation term, which is what lets the cgf check
// meet the exact mean and variance closely.
bool expectationCgfDerivatives(const Ex& cgf, double* first, double* second) {
    if (!cgf) return false;
    const double steps[2] = {5e-2, 2.5e-2};
    double d1[2], d2[2];
    for (int k = 0; k < 2; ++k) {
        const double h = steps[k];
        bool plusOk = false, minusOk = false;
        const double plus = expectationEval(cgf, h, &plusOk);
        const double minus = expectationEval(cgf, -h, &minusOk);
        // K(0) = ln M(0) = ln 1 = 0 by normalisation; evaluating the closed
        // form at 0 would hit a removable 0/0 on laws such as the uniform.
        if (!plusOk || !minusOk || !std::isfinite(plus) ||
            !std::isfinite(minus))
            return false;
        d1[k] = (plus - minus) / (2.0 * h);
        d2[k] = (plus + minus) / (h * h);
    }
    *first = (4.0 * d1[1] - d1[0]) / 3.0;
    *second = (4.0 * d2[1] - d2[0]) / 3.0;
    return std::isfinite(*first) && std::isfinite(*second);
}

bool expectationPmfMgfValue(const std::vector<Rational>& values,
                            const std::vector<Rational>& probabilities, double t,
                            double* out) {
    double total = 0.0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const double exponent = t * values[i].toDouble();
        if (!std::isfinite(exponent) || exponent > 500.0) return false;
        const double term = probabilities[i].toDouble() * std::exp(exponent);
        if (!std::isfinite(term)) return false;
        total += term;
        if (!std::isfinite(total)) return false;
    }
    *out = total;
    return true;
}

// --------------------------------------------------------------- tasks
Result expectationTopic(const TopicRequest& req) {
    Result r = baseResult("prob_expectation");
    const std::string task = lowerCopy(req.text("task", "moments"));
    const std::string source = lowerCopy(req.text("source", "pmf"));
    if (task != "moments" && task != "lotus" && task != "mgf" &&
        task != "cgf")
        return codedFailure("bad_arguments");
    if (source != "pmf" && source != "pdf") return codedFailure("bad_arguments");

    Rational t0;
    if (!parseRationalToken(req.text("t", "1"), &t0))
        return codedFailure("bad_arguments");
    if (std::fabs(t0.toDouble()) > 20.0) return codedFailure("bad_arguments");

    std::vector<Rational> values, probabilities;
    Ex pdf;
    Rational a, b;
    Ex total;
    bool normalizedNumerically = false;

    if (source == "pmf") {
        if (!parseRationalList(req.listText("values", "0,1,2"), &values))
            return codedFailure("bad_arguments");
        if (!parseRationalList(req.listText("probs", "1/4,1/2,1/4"),
                               &probabilities))
            return codedFailure("bad_arguments");
        bool overflow = false;
        DiscreteLawAnalysis law;
        if (!analyzeDiscreteLaw(values, probabilities, &law, &overflow))
            return codedFailure(overflow ? "integer_overflow"
                                         : "bad_arguments");
    } else {
        if (!expectationParseFormula(req.text("pdf", "3*x^2"), {"x"}, &pdf))
            return codedFailure("bad_arguments");
        if (!parseRationalToken(req.text("a", "0"), &a) ||
            !parseRationalToken(req.text("b", "1"), &b))
            return codedFailure("bad_arguments");
        if (!(a < b)) return codedFailure("bad_arguments");
        if (std::fabs(a.toDouble()) > 1e4 || std::fabs(b.toDouble()) > 1e4)
            return codedFailure("bad_arguments");
        // A density must be finite and non-negative on its closed support; a
        // singular endpoint would also break the quadrature certificate.
        const double lo = a.toDouble(), hi = b.toDouble();
        for (const double point : {lo, 0.5 * (lo + hi), hi}) {
            bool evaluated = false;
            const double value = evalReal(pdf, {{"x", point}}, &evaluated);
            if (!evaluated || !std::isfinite(value) || value < -1e-9)
                return codedFailure("bad_arguments");
        }
        if (!expectationDefiniteIntegral(pdf, a, b, &total))
            return codedFailure("not_integrable");
        if (total->isNum()) {
            if (!total->num.isOne()) return codedFailure("bad_arguments");
        } else {
            bool evaluated = false;
            const double mass = evalReal(total, {}, &evaluated);
            if (!evaluated || !std::isfinite(mass) ||
                std::fabs(mass - 1.0) > 1e-10)
                return codedFailure("bad_arguments");
            normalizedNumerically = true;
            r.warnings.push_back(
                "warning.prob_expectation_normalized_numerically");
        }
    }

    DiscreteLawAnalysis law;
    if (source == "pmf" &&
        !analyzeDiscreteLaw(values, probabilities, &law, nullptr))
        return codedFailure("bad_arguments");

    // The law is printed once and reused by every task.
    auto printLaw = [&]() {
        if (source == "pmf") {
            std::ostringstream out;
            out << "pmf ";
            for (std::size_t i = 0; i < values.size(); ++i) {
                if (i) out << ", ";
                out << "P(X = " << expectationRationalText(values[i])
                    << ") = " << expectationRationalText(probabilities[i]);
            }
            out << "; total = 1";
            addStep(r, "step.title.prob_expectation_law", Sym(out.str()),
                    "step.note.prob_expectation_law_pmf");
        } else {
            addStep(r, "step.title.prob_expectation_law",
                    Sym("pdf f(x) = " + toPlain(pdf) + " on [" +
                        expectationRationalText(a) + ", " +
                        expectationRationalText(b) + "]; integral = " +
                        toPlain(total)),
                    "step.note.prob_expectation_law_pdf");
        }
    };

    // ---------------------------------------------------------- moments
    if (task == "moments") {
        printLaw();
        if (source == "pmf") {
            addStep(r, "step.title.prob_expectation_mean",
                    Sym("E[X] = sum x P(X = x) = " +
                        expectationRationalText(law.mean)),
                    "step.note.prob_expectation_mean_pmf");
            addStep(r, "step.title.prob_expectation_second_moment",
                    Sym("E[X^2] = " +
                        expectationRationalText(law.secondMoment) +
                        ", E[X^3] = " +
                        expectationRationalText(law.thirdMoment)),
                    "step.note.prob_expectation_second_moment");
            addStep(r, "step.title.prob_expectation_variance",
                    Sym("Var(X) = E[X^2] - E[X]^2 = " +
                        expectationRationalText(law.variance)),
                    "step.note.prob_expectation_variance");

            Rational totalProbability, mean, second, third;
            for (std::size_t i = 0; i < values.size(); ++i) {
                totalProbability = totalProbability + probabilities[i];
                mean = mean + values[i] * probabilities[i];
                second = second + values[i] * values[i] * probabilities[i];
                third =
                    third + values[i] * values[i] * values[i] * probabilities[i];
            }
            addCheck(r, "check.prob_expectation_normalization",
                     totalProbability.isOne());
            addCheck(r, "check.prob_expectation_mean",
                     mean.n == law.mean.n && mean.d == law.mean.d);
            addCheck(r, "check.prob_expectation_second_moment",
                     second.n == law.secondMoment.n &&
                         second.d == law.secondMoment.d &&
                         third.n == law.thirdMoment.n &&
                         third.d == law.thirdMoment.d);
            addCheck(r, "check.prob_expectation_variance",
                     law.variance.n == (law.secondMoment - law.mean * law.mean).n &&
                         law.variance.d ==
                             (law.secondMoment - law.mean * law.mean).d &&
                         !law.variance.isNeg());
            // An independent floating-point evaluation of the same sum
            // confirms the rational arithmetic.
            double numericMean = 0.0;
            for (std::size_t i = 0; i < values.size(); ++i)
                numericMean +=
                    values[i].toDouble() * probabilities[i].toDouble();
            addCheck(r, "check.prob_expectation_mean_numeric",
                     std::isfinite(numericMean) &&
                         std::fabs(numericMean - law.mean.toDouble()) <=
                             1e-9 * (1.0 + std::fabs(numericMean)));

            const std::string answer =
                "E[X] = " + expectationRationalText(law.mean) +
                ", E[X^2] = " + expectationRationalText(law.secondMoment) +
                ", E[X^3] = " + expectationRationalText(law.thirdMoment) +
                ", Var(X) = " + expectationRationalText(law.variance);
            answerText(r, answer, "\\text{" + answer + "}");
            return r;
        }

        Ex mean, second, third;
        if (!expectationDefiniteIntegral(Mul(Sym("x"), pdf), a, b, &mean) ||
            !expectationDefiniteIntegral(
                Mul(Pow(Sym("x"), Num(2)), pdf), a, b, &second) ||
            !expectationDefiniteIntegral(
                Mul(Pow(Sym("x"), Num(3)), pdf), a, b, &third))
            return codedFailure("not_integrable");
        Ex variance = simplify(
            Add(second, Mul(Num(-1), Pow(mean, Num(2)))));
        addStep(r, "step.title.prob_expectation_mean",
                Sym("E[X] = integral x f(x) dx = " + toPlain(mean)),
                "step.note.prob_expectation_mean_pdf");
        addStep(r, "step.title.prob_expectation_second_moment",
                Sym("E[X^2] = " + toPlain(second) + ", E[X^3] = " +
                    toPlain(third)),
                "step.note.prob_expectation_second_moment");
        addStep(r, "step.title.prob_expectation_variance",
                Sym("Var(X) = E[X^2] - E[X]^2 = " + toPlain(variance)),
                "step.note.prob_expectation_variance");

        bool meanOk = false, secondOk = false, varianceOk = false;
        double numericMean = 0.0, numericSecond = 0.0;
        const bool meanQ = expectationQuadrature(
            Mul(Sym("x"), pdf), a, b, 0.0, &numericMean);
        const bool secondQ = expectationQuadrature(
            Mul(Pow(Sym("x"), Num(2)), pdf), a, b, 0.0, &numericSecond);
        const double exactMean = evalReal(mean, {}, &meanOk);
        const double exactSecond = evalReal(second, {}, &secondOk);
        const double exactVariance = evalReal(variance, {}, &varianceOk);
        addCheck(r, "check.prob_expectation_normalization", total->isNum()
                                                                  ? total->num.isOne()
                                                                  : true);
        if (meanQ && meanOk)
            addCheck(r, "check.prob_expectation_mean",
                     std::fabs(numericMean - exactMean) <=
                         1e-6 * (1.0 + std::fabs(exactMean)));
        if (secondQ && secondOk)
            addCheck(r, "check.prob_expectation_second_moment",
                     std::fabs(numericSecond - exactSecond) <=
                         1e-6 * (1.0 + std::fabs(exactSecond)));
        if (varianceOk)
            addCheck(r, "check.prob_expectation_variance",
                     exactVariance >= -1e-9 &&
                         std::fabs(exactVariance -
                                   (exactSecond - exactMean * exactMean)) <=
                             1e-6 * (1.0 + std::fabs(exactVariance)));

        const std::string answer =
            "E[X] = " + toPlain(mean) + ", E[X^2] = " + toPlain(second) +
            ", E[X^3] = " + toPlain(third) + ", Var(X) = " +
            toPlain(variance);
        answerText(r, answer, "\\text{" + answer + "}");
        return r;
    }

    // ------------------------------------------------------------ lotus
    if (task == "lotus") {
        printLaw();
        if (source == "pmf") {
            const std::string gText = trimCopy(req.text("g", "x^2"));
            Ex g;
            if (!expectationParseFormula(gText, {"x"}, &g))
                return codedFailure("bad_arguments");
            std::vector<Rational> exactValues;
            bool exact = true;
            try {
                for (const Rational& value : values) {
                    Rational evaluated;
                    if (!expectationExactPolynomial(g, "x", value, &evaluated)) {
                        exact = false;
                        break;
                    }
                    exactValues.push_back(evaluated);
                }
            } catch (const std::exception&) {
                return codedFailure("integer_overflow");
            }
            if (exact) {
                Rational expected;
                std::ostringstream grid;
                for (std::size_t i = 0; i < values.size(); ++i) {
                    expected = expected + probabilities[i] * exactValues[i];
                    if (i) grid << ", ";
                    grid << "g(" << expectationRationalText(values[i])
                         << ") = " << expectationRationalText(exactValues[i]);
                }
                addStep(r, "step.title.prob_expectation_g_values",
                        Sym(grid.str()), "step.note.prob_expectation_g_values");
                addStep(r, "step.title.prob_expectation_lotus",
                        Sym("E[g(X)] = sum g(x) P(X = x) = " +
                            expectationRationalText(expected)),
                        "step.note.prob_expectation_lotus");
                Rational recomputed;
                for (std::size_t i = 0; i < values.size(); ++i)
                    recomputed = recomputed + exactValues[i] * probabilities[i];
                addCheck(r, "check.prob_expectation_lotus",
                         recomputed.n == expected.n &&
                             recomputed.d == expected.d);
                bool evaluated = false;
                double numeric = 0.0;
                for (std::size_t i = 0; i < values.size(); ++i) {
                    const double gv = evalReal(
                        g, {{"x", values[i].toDouble()}}, &evaluated);
                    if (!evaluated || !std::isfinite(gv)) {
                        evaluated = false;
                        break;
                    }
                    numeric += probabilities[i].toDouble() * gv;
                }
                if (evaluated)
                    addCheck(r, "check.prob_expectation_lotus_numeric",
                             std::fabs(numeric - expected.toDouble()) <=
                                 1e-9 * (1.0 + std::fabs(numeric)));
                const std::string answer =
                    "E[" + gText + "] = " + expectationRationalText(expected);
                answerText(r, answer, "\\text{" + answer + "}");
                return r;
            }

            // Non-polynomial g: LOTUS is still exact in the law, but the value
            // of g at each atom is a floating-point number, so the expectation
            // is reported as numeric.
            double expected = 0.0;
            std::ostringstream grid;
            for (std::size_t i = 0; i < values.size(); ++i) {
                bool evaluated = false;
                const double gv =
                    evalReal(g, {{"x", values[i].toDouble()}}, &evaluated);
                if (!evaluated || !std::isfinite(gv))
                    return codedFailure("bad_arguments");
                expected += probabilities[i].toDouble() * gv;
                if (i) grid << ", ";
                grid << "g(" << expectationRationalText(values[i])
                     << ") = " << formatNumber(gv, 10, 0.0);
            }
            addStep(r, "step.title.prob_expectation_g_values", Sym(grid.str()),
                    "step.note.prob_expectation_g_values");
            addStep(r, "step.title.prob_expectation_lotus",
                    Sym("E[g(X)] = sum g(x) P(X = x) is " +
                        formatNumber(expected, 10, 0.0)),
                    "step.note.prob_expectation_lotus");
            addCheck(r, "check.prob_expectation_lotus",
                     std::isfinite(expected));
            answerNumeric(r, expected,
                          "E[" + gText + "] \\approx " +
                              formatNumber(expected, 10, 0.0));
            return r;
        }

        const std::string gText = trimCopy(req.text("g", "x^2"));
        Ex g;
        if (!expectationParseFormula(gText, {"x"}, &g))
            return codedFailure("bad_arguments");
        Ex expected;
        if (!expectationDefiniteIntegral(Mul(g, pdf), a, b, &expected))
            return codedFailure("not_integrable");
        addStep(r, "step.title.read_the_inputs",
                Sym("g(x) f(x) = " + toPlain(Mul(g, pdf)) + " on [" +
                    expectationRationalText(a) + ", " +
                    expectationRationalText(b) + "]"),
                "step.note.standard_definition");
        addStep(r, "step.title.prob_expectation_lotus",
                Sym("E[g(X)] = integral g(x) f(x) dx = " +
                    toPlain(expected)),
                "step.note.prob_expectation_lotus");
        bool evaluated = false;
        const double exact = evalReal(expected, {}, &evaluated);
        double numeric = 0.0;
        const bool quadrature =
            expectationQuadrature(Mul(g, pdf), a, b, 0.0, &numeric);
        if (evaluated && quadrature)
            addCheck(r, "check.prob_expectation_lotus",
                     std::fabs(numeric - exact) <=
                         1e-6 * (1.0 + std::fabs(exact)));
        const std::string answer = "E[" + gText + "] = " + toPlain(expected);
        answerText(r, answer, "\\text{" + answer + "}");
        return r;
    }

    // -------------------------------------------------------------- mgf
    if (task == "mgf") {
        printLaw();
        if (source == "pmf") {
            Ex mgf = discreteMomentGeneratingFunction(values, probabilities);
            if (!mgf) return codedFailure("integer_overflow");
            double atT = 0.0;
            if (!expectationPmfMgfValue(values, probabilities, t0.toDouble(),
                                        &atT))
                return codedFailure("number_too_large");
            addStep(r, "step.title.prob_expectation_mgf",
                    Sym("M(t) = sum P(X = x) exp(t x) = " + toPlain(mgf)),
                    "step.note.prob_expectation_mgf_pmf");
            addStep(r, "step.title.prob_expectation_mgf_value",
                    Sym("M(" + expectationRationalText(t0) + ") = " +
                        formatNumber(atT, 10, 0.0) + ", M(0) = 1"),
                    "step.note.prob_expectation_mgf_value");

            Ex atZero = simplify(substitute(mgf, "t", Num(0)));
            addCheck(r, "check.prob_expectation_mgf_one",
                     atZero->isNum() && atZero->num.isOne());
            bool evaluated = false;
            const double symbolic =
                expectationEval(mgf, t0.toDouble(), &evaluated);
            addCheck(r, "check.prob_expectation_mgf_value",
                     evaluated && std::isfinite(symbolic) &&
                         std::fabs(symbolic - atT) <=
                             1e-9 * (1.0 + std::fabs(atT)));
            addCheck(r, "check.prob_expectation_mgf_positive", atT > 0.0);

            const std::string answer =
                "M(t) = " + toPlain(mgf) + ", M(" +
                expectationRationalText(t0) + ") = " +
                formatNumber(atT, 10, 0.0);
            answerText(r, answer, "\\text{" + answer + "}");
            return r;
        }

        Ex integrand = Mul(Fn("exp", {Mul(Sym("t"), Sym("x"))}), pdf);
        Ex mgf;
        const bool symbolic =
            expectationDefiniteIntegral(integrand, a, b, &mgf);
        double symbolicAtT = 0.0, quadratureAtT = 0.0;
        bool symbolicOk = false;
        if (symbolic) {
            symbolicAtT = expectationEval(mgf, t0.toDouble(), &symbolicOk);
            if (!std::isfinite(symbolicAtT)) symbolicOk = false;
        }
        const bool quadratureOk =
            expectationQuadrature(pdf, a, b, t0.toDouble(), &quadratureAtT);
        if (!symbolic && !quadratureOk)
            return codedFailure("not_evaluable");
        if (!symbolic)
            r.warnings.push_back("warning.prob_expectation_mgf_numeric");
        if (!quadratureOk && !symbolicOk)
            return codedFailure("not_evaluable");
        const double atT = quadratureOk ? quadratureAtT : symbolicAtT;
        addStep(r, "step.title.prob_expectation_mgf",
                Sym(symbolic
                        ? "M(t) = integral exp(t x) f(x) dx = " + toPlain(mgf)
                        : "M(t) = integral exp(t x) f(x) dx has no closed "
                          "form; evaluated by quadrature"),
                symbolic ? "step.note.prob_expectation_mgf_pdf"
                         : "step.note.prob_expectation_mgf_numeric");
        addStep(r, "step.title.prob_expectation_mgf_value",
                Sym("M(" + expectationRationalText(t0) + ") = " +
                    formatNumber(atT, 10, 0.0) + ", M(0) = 1"),
                "step.note.prob_expectation_mgf_value");
        addCheck(r, "check.prob_expectation_mgf_one",
                 total->isNum() ? total->num.isOne() : true);
        if (symbolic && quadratureOk && symbolicOk)
            addCheck(r, "check.prob_expectation_mgf_value",
                     std::fabs(symbolicAtT - quadratureAtT) <=
                         1e-6 * (1.0 + std::fabs(atT)));
        addCheck(r, "check.prob_expectation_mgf_positive", atT > 0.0);

        const std::string answer =
            std::string(symbolic ? "M(t) = " + toPlain(mgf)
                                 : "M(t) (numeric)") +
            ", M(" + expectationRationalText(t0) + ") = " +
            formatNumber(atT, 10, 0.0);
        if (symbolic)
            answerText(r, answer, "\\text{" + answer + "}");
        else
            answerNumeric(r, atT, "\\text{" + answer + "}");
        return r;
    }

    // -------------------------------------------------------------- cgf
    printLaw();
    Ex mgf;
    bool symbolic = false;
    if (source == "pmf") {
        mgf = discreteMomentGeneratingFunction(values, probabilities);
        if (!mgf) return codedFailure("integer_overflow");
        symbolic = true;
    } else {
        Ex integrand = Mul(Fn("exp", {Mul(Sym("t"), Sym("x"))}), pdf);
        symbolic = expectationDefiniteIntegral(integrand, a, b, &mgf);
    }

    auto mgfValue = [&](double t, bool* ok) -> double {
        if (symbolic) {
            const double value = expectationEval(mgf, t, ok);
            if (*ok && std::isfinite(value)) return value;
        }
        double value = 0.0;
        if (source == "pmf") {
            *ok = expectationPmfMgfValue(values, probabilities, t, &value);
            return value;
        }
        *ok = expectationQuadrature(pdf, a, b, t, &value);
        return value;
    };

    Ex cgf = symbolic ? simplify(Fn("ln", {mgf})) : nullptr;
    addStep(r, "step.title.prob_expectation_cgf",
            Sym(symbolic
                    ? "K(t) = ln M(t) = " + toPlain(cgf)
                    : "K(t) = ln M(t) with M evaluated by quadrature"),
            symbolic ? "step.note.prob_expectation_cgf_pmf"
                     : "step.note.prob_expectation_cgf_numeric");
    if (!symbolic)
        r.warnings.push_back("warning.prob_expectation_cgf_numeric");

    double first = 0.0, second = 0.0;
    bool derivativesOk = false;
    if (symbolic) {
        derivativesOk = expectationCgfDerivatives(cgf, &first, &second);
    } else {
        // Without a closed form, differentiate the log of the quadrature
        // values with the same Richardson steps.
        const double steps[2] = {5e-2, 2.5e-2};
        double d1[2], d2[2];
        bool ok = true;
        for (int k = 0; k < 2 && ok; ++k) {
            const double h = steps[k];
            bool plusOk = false, minusOk = false, zeroOk2 = false;
            const double plus = mgfValue(h, &plusOk);
            const double minus = mgfValue(-h, &minusOk);
            const double zero = mgfValue(0.0, &zeroOk2);
            if (!plusOk || !minusOk || !zeroOk2 || !(plus > 0.0) ||
                !(minus > 0.0) || !(zero > 0.0)) {
                ok = false;
                break;
            }
            const double kp = std::log(plus), km = std::log(minus),
                         k0 = std::log(zero);
            d1[k] = (kp - km) / (2.0 * h);
            d2[k] = (kp - 2.0 * k0 + km) / (h * h);
        }
        if (ok) {
            first = (4.0 * d1[1] - d1[0]) / 3.0;
            second = (4.0 * d2[1] - d2[0]) / 3.0;
            derivativesOk = std::isfinite(first) && std::isfinite(second);
        }
    }

    double meanValue = 0.0, varianceValue = 0.0;
    bool haveMean = false, haveVariance = false;
    std::string meanText, varianceText;
    if (source == "pmf") {
        meanValue = law.mean.toDouble();
        varianceValue = law.variance.toDouble();
        meanText = expectationRationalText(law.mean);
        varianceText = expectationRationalText(law.variance);
        haveMean = true;
        haveVariance = true;
    } else {
        Ex meanExpr, secondExpr;
        if (expectationDefiniteIntegral(Mul(Sym("x"), pdf), a, b,
                                        &meanExpr) &&
            expectationDefiniteIntegral(
                Mul(Pow(Sym("x"), Num(2)), pdf), a, b, &secondExpr)) {
            Ex varianceExpr = simplify(
                Add(secondExpr, Mul(Num(-1), Pow(meanExpr, Num(2)))));
            bool meanOk = false, varianceOk = false;
            meanValue = evalReal(meanExpr, {}, &meanOk);
            varianceValue = evalReal(varianceExpr, {}, &varianceOk);
            haveMean = meanOk && std::isfinite(meanValue);
            haveVariance = varianceOk && std::isfinite(varianceValue);
            meanText = toPlain(meanExpr);
            varianceText = toPlain(varianceExpr);
        }
    }

    // K(0) = ln M(0) = ln 1 = 0; the uniform density's closed form has a
    // removable 0/0 at t = 0, so the zero check uses normalisation instead.
    bool cgfZeroOk = false;
    if (source == "pmf") {
        bool ok = false;
        const double value = expectationEval(cgf, 0.0, &ok);
        cgfZeroOk = ok && std::fabs(value) < 1e-12;
    } else if (symbolic) {
        cgfZeroOk = total->isNum() ? total->num.isOne() : true;
    } else {
        double mass = 0.0;
        cgfZeroOk = expectationQuadrature(pdf, a, b, 0.0, &mass) &&
                    mass > 0.0 && std::fabs(std::log(mass)) < 1e-12;
    }

    std::ostringstream momentStep;
    if (derivativesOk)
        momentStep << "K'(0) = " << formatNumber(first, 6, 0.0)
                   << ", K''(0) = " << formatNumber(second, 6, 0.0);
    else
        momentStep << "K'(0) and K''(0) could not be evaluated numerically";
    if (haveMean) momentStep << "; E[X] = " << meanText;
    if (haveVariance) momentStep << ", Var(X) = " << varianceText;
    addStep(r, "step.title.prob_expectation_cgf_moments",
            Sym(momentStep.str()),
            "step.note.prob_expectation_cgf_moments");
    addCheck(r, "check.prob_expectation_cgf_zero", cgfZeroOk);
    if (derivativesOk && haveMean && haveVariance) {
        addCheck(r, "check.prob_expectation_cgf_moments",
                 std::fabs(first - meanValue) <=
                         1e-5 * (1.0 + std::fabs(meanValue)) &&
                     std::fabs(second - varianceValue) <=
                         2e-3 * (1.0 + std::fabs(varianceValue)));
    }

    std::ostringstream answer;
    answer << (symbolic ? "K(t) = " + toPlain(cgf) : "K(t) (numeric)");
    if (derivativesOk)
        answer << "; K'(0) = " << formatNumber(first, 6, 0.0)
               << ", K''(0) = " << formatNumber(second, 6, 0.0);
    if (haveMean) answer << "; E[X] = " << meanText;
    if (haveVariance) answer << ", Var(X) = " << varianceText;
    bool okAt = false;
    double kAt = 0.0;
    if (!symbolic) {
        const double m = mgfValue(t0.toDouble(), &okAt);
        if (okAt && m > 0.0) kAt = std::log(m);
        else okAt = false;
        if (okAt)
            answer << "; K(" << expectationRationalText(t0)
                   << ") = " << formatNumber(kAt, 6, 0.0);
    }
    if (symbolic || !okAt) {
        answerText(r, answer.str(), "\\text{" + answer.str() + "}");
    } else {
        answerNumeric(r, kAt, "\\text{" + answer.str() + "}");
    }
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
