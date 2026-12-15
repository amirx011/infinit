// Infinit Lab — discrete mathematics and probability workbenches: markov_moments implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ------------------------------------------------------- Markov and moments
Result markovTopic(const TopicRequest& req) {
    Result r = baseResult("prob_markov");
    const std::string raw = req.matrixText("matrix", "1/2,1/2;1/3,2/3");
    std::vector<std::vector<Rational>> transition;
    for (const auto& row : splitOn(raw, ';', '\n')) {
        std::vector<Rational> values;
        if (!parseRationalList(row, &values)) return codedFailure("bad_arguments");
        transition.push_back(values);
    }
    if (transition.empty()) return codedFailure("bad_arguments");
    for (const auto& row : transition) {
        if (row.size() != transition.size()) return codedFailure("bad_arguments");
    }
    MarkovChainResult chain;
    if (!infinit::probability::analyzeMarkovChain(transition, &chain)) {
        return codedFailure("bad_arguments");
    }
    if (!chain.stochastic) return codedFailure("bad_arguments");
    if (chain.stationary.empty()) return codedFailure("no_closed_form");

    const std::string stepsText = trimCopy(req.text("steps", ""));
    long long steps = 0;
    bool hasSteps = !stepsText.empty();
    if (hasSteps && (!intParam(req, "steps", 0, &steps) || steps < 0 ||
                     steps > 100000)) {
        return codedFailure("bad_arguments");
    }
    std::vector<Rational> initial;
    const std::string initialText = trimCopy(req.text("initial", ""));
    const bool hasInitial = !initialText.empty();
    if (hasInitial) {
        if (!parseRationalList(initialText, &initial) ||
            initial.size() != transition.size()) {
            return codedFailure("bad_arguments");
        }
        Rational sum(0);
        for (const auto& value : initial) {
            if (value.isNeg()) return codedFailure("bad_arguments");
            sum = sum + value;
        }
        if (!sum.isOne()) return codedFailure("bad_arguments");
        if (!hasSteps) {
            steps = 1;
            hasSteps = true;
        }
    }

    std::vector<std::vector<Rational>> power;
    if (hasSteps &&
        !infinit::probability::markovPower(transition, static_cast<int>(steps),
                                           &power)) {
        return codedFailure("not_evaluable");
    }

    auto matrixText = [](const std::vector<std::vector<Rational>>& values) {
        std::string text;
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (i) text += "; ";
            text += joinRationals(values[i]);
        }
        return text;
    };
    auto vectorText = [](const std::vector<Rational>& values) {
        return joinRationals(values);
    };

    std::ostringstream plain;
    std::ostringstream latex;
    if (hasInitial) {
        std::vector<Rational> distribution(transition.size(), Rational(0));
        for (std::size_t i = 0; i < transition.size(); ++i)
            for (std::size_t j = 0; j < transition.size(); ++j)
                if (!initial[i].isZero() && !power[i][j].isZero())
                    distribution[j] =
                        distribution[j] + initial[i] * power[i][j];
        plain << "distribution after " << steps << " steps = ("
              << vectorText(distribution) << ")";
        latex << "\\pi P^{" << steps << "} = \\left(";
        for (std::size_t i = 0; i < distribution.size(); ++i) {
            if (i) latex << ",\\ ";
            latex << toLatex(Num(distribution[i]));
        }
        latex << "\\right)";
        r.functions.push_back("initial distribution: (" +
                              vectorText(initial) + ")");
        bool stochastic = true;
        for (const auto& value : distribution)
            if (value.isNeg()) stochastic = false;
        Rational total(0);
        for (const auto& value : distribution) total = total + value;
        addCheck(r, "check.markov_initial_stochastic", stochastic && total.isOne());
    } else if (hasSteps) {
        plain << "P^" << steps << " = " << matrixText(power);
        latex << "P^{" << steps << "} = \\begin{pmatrix}";
        for (std::size_t i = 0; i < power.size(); ++i) {
            if (i) latex << "\\\\";
            for (std::size_t j = 0; j < power[i].size(); ++j) {
                if (j) latex << " & ";
                latex << toLatex(Num(power[i][j]));
            }
        }
        latex << "\\end{pmatrix}";
        r.functions.push_back("P^" + std::to_string(steps) + ": " +
                              matrixText(power));
        bool stochastic = true;
        for (const auto& row : power) {
            Rational sum(0);
            for (const auto& value : row) sum = sum + value;
            if (!sum.isOne()) stochastic = false;
        }
        addCheck(r, "check.markov_power_stochastic", stochastic);
    } else {
        for (std::size_t c = 0; c < chain.stationary.size(); ++c) {
            if (c) {
                plain << " | ";
                latex << ",\\quad ";
            }
            plain << "pi = (" << joinRationals(chain.stationary[c]) << ")";
            latex << "\\pi = \\left(";
            for (std::size_t i = 0; i < chain.stationary[c].size(); ++i) {
                if (i) latex << ",\\ ";
                latex << toLatex(Num(chain.stationary[c][i]));
            }
            latex << "\\right)";
        }
    }

    std::string classesText = "closed classes:";
    for (std::size_t c = 0; c < chain.closedClasses.size(); ++c) {
        if (c) classesText += ";";
        classesText += " {";
        for (std::size_t i = 0; i < chain.closedClasses[c].size(); ++i) {
            if (i) classesText += ",";
            classesText += std::to_string(chain.closedClasses[c][i]);
        }
        classesText += "} period " +
                       std::to_string(c < chain.periods.size()
                                          ? chain.periods[c]
                                          : 1);
    }
    r.functions.push_back(classesText);

    infinit::probability::MarkovAbsorptionResult absorption;
    if (!infinit::probability::markovAbsorption(transition, &absorption)) {
        return codedFailure("not_evaluable");
    }
    std::string absorbingText = "absorbing states:";
    for (const int state : absorption.absorbingStates)
        absorbingText += " " + std::to_string(state);
    if (!absorption.absorbingStates.empty())
        r.functions.push_back(absorbingText);
    if (absorption.absorbing) {
        std::string transientText = "transient states:";
        for (const int state : absorption.transientStates)
            transientText += " " + std::to_string(state);
        r.functions.push_back(transientText);
        r.functions.push_back("expected visits: " +
                              matrixText(absorption.expectedVisits));
        r.functions.push_back("absorption probabilities: " +
                              matrixText(absorption.absorptionProbabilities));
        std::string stepText = "expected steps to absorption:";
        for (const auto& value : absorption.expectedSteps)
            stepText += " " + joinRationals(std::vector<Rational>{value});
        r.functions.push_back(stepText);
        bool rowsSum = true;
        for (const auto& row : absorption.absorptionProbabilities) {
            Rational sum(0);
            for (const auto& value : row) sum = sum + value;
            if (!sum.isOne()) rowsSum = false;
        }
        addCheck(r, "check.markov_absorption_rows_sum_one", rowsSum);
    }

    addStep(r, "step.title.apply_the_formula",
            Sym(hasSteps ? "P^k and pi_0 P^k" : "pi P = pi,  sum_i pi_i = 1"),
            "step.note.exact_rational_arithmetic");
    answerText(r, plain.str(), latex.str());
    bool periodValid = chain.periods.size() == chain.closedClasses.size();
    for (std::size_t c = 0; c < chain.periods.size() && periodValid; ++c) {
        const int period = chain.periods[c];
        const auto size = static_cast<int>(chain.closedClasses[c].size());
        periodValid = period >= 1 && period <= size && size % period == 0;
    }
    addCheck(r, "check.markov_period_positive", periodValid);
    bool normalised = true;
    for (const auto& row : chain.stationary) {
        Rational sum(0);
        for (const auto& p : row) sum = sum + p;
        if (!(sum == Rational(1))) normalised = false;
    }
    addCheck(r, "check.matrix_is_stochastic", chain.stochastic);
    addCheck(r, "check.probability_is_valid", normalised);
    return r;
}

Result mgfTopic(const TopicRequest& req) {
    Result r = baseResult("prob_mgf");
    long long n = 0;
    if (!intParam(req, "n", 2, &n)) return codedFailure("bad_arguments");
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || n > 64) return codedFailure("bad_arguments");
    const Ex mgf = infinit::probability::binomialMgf(static_cast<int>(n), p);
    if (!mgf) return codedFailure("no_closed_form");
    addStep(r, "step.title.apply_the_formula",
            Sym("M_X(t) = (q + p e^t)^n"),
            "step.note.standard_definition");
    r.solution = mgf;
    r.solutionLatex = toLatex(mgf);
    // Every moment generating function takes the value 1 at t = 0.
    bool evaluated = false;
    const double atZero = evalReal(mgf, {{"t", 0.0}}, &evaluated);
    addCheck(r, "check.definition_applies",
             evaluated && std::isfinite(atZero) && std::fabs(atZero - 1.0) <= 1e-12,
             "", "", "M_X(0) = 1");
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
