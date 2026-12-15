// Infinit Lab — discrete mathematics and probability workbenches: conditioning implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// ------------------------------------------------------------- conditioning

// A sequence of evidence rounds is written as `;`-separated rows of
// `,`-separated likelihoods, one column per hypothesis:
//   "1/5,1/4,1/2;1/2,1/3,1/6"
// An empty row, a ragged row or a value outside [0, 1] is invalid input.
bool parseEvidenceRounds(const std::string& text, std::size_t hypotheses,
                         std::vector<std::vector<Rational>>* rounds) {
    rounds->clear();
    std::vector<std::string> chunks;
    std::string current;
    for (const char ch : text) {
        if (ch == ';') {
            chunks.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    chunks.push_back(current);
    for (const auto& chunk : chunks) {
        if (trimCopy(chunk).empty()) return false;
        std::vector<Rational> row;
        if (!parseRationalList(chunk, &row) || row.size() != hypotheses) {
            return false;
        }
        for (const auto& value : row) {
            if (value < Rational(0) || Rational(1) < value) return false;
        }
        rounds->push_back(row);
    }
    return !rounds->empty();
}

Result bayesTopic(const TopicRequest& req) {
    Result r = baseResult("prob_bayes");
    std::vector<Rational> priors;
    if (!parseRationalList(req.listText("priors", "1/2,1/3,1/6"), &priors) ||
        priors.empty()) {
        return codedFailure("bad_arguments");
    }
    std::vector<std::vector<Rational>> rounds;
    const std::string evidenceText = trimCopy(req.listText("evidence", ""));
    if (!evidenceText.empty()) {
        if (!parseEvidenceRounds(evidenceText, priors.size(), &rounds)) {
            return codedFailure("bad_arguments");
        }
    } else {
        std::vector<Rational> likelihoods;
        if (!parseRationalList(req.listText("likelihoods", "1/5,1/4,1/2"),
                               &likelihoods) ||
            likelihoods.size() != priors.size()) {
            return codedFailure("bad_arguments");
        }
        rounds.push_back(likelihoods);
    }

    // `posterior` walks the sequential update; `joint` keeps the product of
    // the likelihoods so the last answer can be certified against the
    // one-shot joint-likelihood form.
    std::vector<Rational> posterior = priors;
    std::vector<Rational> joint(priors.size(), Rational(1));
    std::ostringstream plain;
    std::ostringstream latex;
    for (std::size_t round = 0; round < rounds.size(); ++round) {
        const std::vector<Rational>& likelihoods = rounds[round];
        std::vector<Rational> next;
        if (!infinit::probability::bayesPosterior(posterior, likelihoods,
                                                  &next)) {
            return codedFailure("bad_arguments");
        }
        Rational normaliser(0);
        for (std::size_t i = 0; i < priors.size(); ++i) {
            normaliser = normaliser + posterior[i] * likelihoods[i];
            joint[i] = joint[i] * likelihoods[i];
        }
        if (rounds.size() > 1) {
            // `normaliser` is the probability of the new evidence given the
            // evidence that came before, so the label carries the condition.
            std::string evidencePlain = "E" + std::to_string(round + 1);
            std::string evidenceLatex =
                "E_{" + std::to_string(round + 1) + "}";
            if (round > 0) {
                evidencePlain += "|E1";
                evidenceLatex += "\\mid E_1";
                for (std::size_t j = 2; j <= round; ++j) {
                    evidencePlain += ",E" + std::to_string(j);
                    evidenceLatex += ",E_{" + std::to_string(j) + "}";
                }
            }
            plain << "Round " << (round + 1) << ": P(E" << (round + 1)
                  << "|H_i) = " << joinRationals(likelihoods) << "; P("
                  << evidencePlain << ") = " << toPlain(Num(normaliser))
                  << "\n";
            latex << "\\text{Round " << (round + 1) << ": } P(E_{"
                  << (round + 1) << "}\\mid H_i) = ";
            for (std::size_t i = 0; i < likelihoods.size(); ++i) {
                if (i) latex << ",\\ ";
                latex << toLatex(Num(likelihoods[i]));
            }
            latex << ",\\quad P(" << evidenceLatex << ") = "
                  << toLatex(Num(normaliser)) << "\\\\\n";
        }
        // A single round keeps the original `P(H1|E)` label; later rounds
        // name the evidence that has accumulated so far.
        std::string condPlain = "E";
        std::string condLatex = "E";
        if (rounds.size() > 1) {
            condPlain = "E1";
            condLatex = "E_1";
            for (std::size_t j = 2; j <= round + 1; ++j) {
                condPlain += ",E" + std::to_string(j);
                condLatex += ",E_{" + std::to_string(j) + "}";
            }
        }
        for (std::size_t i = 0; i < posterior.size(); ++i) {
            if (i) {
                plain << ", ";
                latex << ",\\quad ";
            }
            plain << "P(H" << (i + 1) << "|" << condPlain
                  << ") = " << toPlain(Num(next[i]));
            latex << "P(H_{" << (i + 1) << "}\\mid " << condLatex
                  << ") = " << toLatex(Num(next[i]));
        }
        if (rounds.size() > 1) {
            plain << "\n";
            latex << "\\\\\n";
        }
        posterior = next;
    }

    addStep(r, "step.title.list_the_events",
            Sym("priors: " + joinRationals(priors)),
            "step.note.standard_definition");
    if (rounds.size() > 1) {
        addStep(r, "step.title.update_with_the_evidence",
                Sym("posterior_r = P(E_r|H_i) posterior_{r-1} / "
                    "sum_i P(E_r|H_i) posterior_{r-1}"),
                "step.note.sequential_update");
    } else {
        addStep(r, "step.title.compute_the_posterior",
                Sym("P(H_i|E) = P(E|H_i) P(H_i) / sum_j P(E|H_j) P(H_j)"),
                "step.note.exact_rational_arithmetic");
    }
    answerText(r, plain.str(), latex.str());
    Rational total(0);
    for (const auto& p : posterior) total = total + p;
    addCheck(r, "check.probability_is_valid", total == Rational(1));
    if (rounds.size() > 1) {
        std::vector<Rational> jointPosterior;
        if (!infinit::probability::bayesPosterior(priors, joint,
                                                  &jointPosterior)) {
            return codedFailure("bad_arguments");
        }
        bool matches = jointPosterior.size() == posterior.size();
        for (std::size_t i = 0; matches && i < posterior.size(); ++i) {
            matches = jointPosterior[i] == posterior[i];
        }
        addCheck(r, "check.sequential_update_matches_joint", matches);
    }
    return r;
}

Result totalProbabilityTopic(const TopicRequest& req) {
    Result r = baseResult("prob_total");
    std::vector<Rational> priors;
    if (!parseRationalList(req.listText("priors", "1/2,1/3,1/6"), &priors) ||
        priors.empty()) {
        return codedFailure("bad_arguments");
    }
    const std::string evidenceText = trimCopy(req.listText("evidence", ""));
    if (evidenceText.empty()) {
        std::vector<Rational> likelihoods;
        if (!parseRationalList(req.listText("likelihoods", "1/5,1/4,1/2"),
                               &likelihoods) ||
            likelihoods.size() != priors.size()) {
            return codedFailure("bad_arguments");
        }
        Rational value;
        if (!infinit::probability::totalProbability(priors, likelihoods,
                                                    &value)) {
            return codedFailure("bad_arguments");
        }
        addStep(r, "step.title.apply_the_formula",
                Sym("P(E) = sum_i P(E|H_i) P(H_i)"),
                "step.note.exact_rational_arithmetic");
        answerExact(r, value, "P(E) = " + toLatex(Num(value)));
        addCheck(r, "check.probability_is_valid",
                 !(value < Rational(0)) && !(Rational(1) < value));
        return r;
    }

    std::vector<std::vector<Rational>> rounds;
    if (!parseEvidenceRounds(evidenceText, priors.size(), &rounds)) {
        return codedFailure("bad_arguments");
    }
    // `branch` holds the unnormalised joint probability of each hypothesis
    // and every evidence round seen so far; `previous` is the evidence
    // probability of the rounds before the current one.
    std::vector<Rational> branch = priors;
    Rational previous(1);
    for (std::size_t round = 0; round < rounds.size(); ++round) {
        Rational total(0);
        for (std::size_t i = 0; i < priors.size(); ++i) {
            branch[i] = branch[i] * rounds[round][i];
            total = total + branch[i];
        }
        if (total.isZero()) return codedFailure("bad_arguments");
        if (round == 0) {
            addStep(r, "step.title.apply_the_formula",
                    Sym("P(E1) = sum_i P(E1|H_i) P(H_i)"),
                    "step.note.exact_rational_arithmetic");
        } else {
            addStep(r, "step.title.apply_the_formula",
                    Sym("P(E" + std::to_string(round + 1) + "|E1" +
                        (round > 1 ? ",...,E" + std::to_string(round) : "") +
                        ") = " + toPlain(Num(total / previous))),
                    "step.note.sequential_update");
        }
        previous = total;
    }
    addStep(r, "step.title.multiply_the_branch_probabilities",
            Sym("branch products: " + joinRationals(branch)),
            "step.note.sequential_update");
    const std::string jointLabel =
        rounds.size() == 1
            ? "P(E_1) = "
            : "P(E_1 \\cap \\cdots \\cap E_" +
                  std::to_string(rounds.size()) + ") = ";
    answerExact(r, previous, jointLabel + toLatex(Num(previous)));
    addCheck(r, "check.probability_is_valid",
             !(previous < Rational(0)) && !(Rational(1) < previous));
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
