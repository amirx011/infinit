// Infinit Lab — discrete mathematics and probability workbenches: logic implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// -------------------------------------------------------------------- logic
Result booleanTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_boolean");
    const std::string formula = req.text("formula", "p & (q | !p)");
    TruthTable table;
    std::string error;
    if (!infinit::discrete::truthTable(formula, &table, &error)) {
        return codedFailure("bad_expression");
    }
    std::ostringstream header;
    for (const auto& variable : table.variables) header << variable << "  ";
    header << "| f";
    std::ostringstream rows;
    for (std::size_t i = 0; i < table.assignments.size(); ++i) {
        for (const int value : table.assignments[i]) rows << value << "  ";
        rows << "| " << table.outputs[i] << "\n";
    }
    addStep(r, "step.title.build_the_table", Sym(header.str()),
            "step.note.enumeration_is_exhaustive");
    // The rows are the point of the truth table; keep them next to the header
    // instead of building a table and showing only its column names.
    std::ostringstream tableText;
    tableText << header.str() << "\n" << rows.str();
    r.functions.push_back(tableText.str());

    std::string classification;
    if (table.contradiction) {
        classification = "contradiction";
    } else if (table.tautology) {
        classification = "tautology";
    } else if (table.satisfiable) {
        classification = "satisfiable";
    } else {
        classification = "unsatisfiable";
    }
    const std::string dnf = infinit::discrete::canonicalDnf(table);
    const std::string cnf = infinit::discrete::canonicalCnf(table);
    const std::string sop = infinit::discrete::minimalSop(table);
    const std::string pos = infinit::discrete::minimalPos(table);
    addStep(r, "step.title.discrete_boolean_forms",
            Sym("DNF: " + dnf + "\nCNF: " + cnf),
            "step.note.discrete_boolean_forms");
    // Above six variables Quine–McCluskey is not attempted; the canonical
    // forms still describe the function exactly.
    const std::string minimalSopText = sop.empty() ? dnf : sop;
    const std::string minimalPosText = pos.empty() ? cnf : pos;
    addStep(r, "step.title.discrete_boolean_minimal",
            Sym("SOP: " + minimalSopText + "\nPOS: " + minimalPosText),
            "step.note.discrete_boolean_minimal");

    const std::string kmap = infinit::discrete::karnaughMap(table);
    if (!kmap.empty()) {
        addStep(r, "step.title.discrete_boolean_kmap", Sym("K-map"),
                "step.note.discrete_boolean_kmap");
        r.functions.push_back("K-map:\n" + kmap);
    }

    std::ostringstream plain;
    plain << classification << " (" << table.outputs.size() << " rows)"
          << ", DNF = " << dnf << ", SOP = " << minimalSopText
          << ", POS = " << minimalPosText;

    auto verifyForm = [&](const std::string& key, const std::string& form) {
        if (form.empty()) return;
        bool equivalent = false;
        std::string witness;
        const bool parsed = infinit::discrete::booleanEquivalent(
            formula, form, &equivalent, &witness, nullptr);
        addCheck(r, key, parsed && equivalent, "", "{}",
                 parsed && !equivalent ? witness : "");
    };
    verifyForm("check.discrete_boolean_minimal_sop", minimalSopText);
    verifyForm("check.discrete_boolean_minimal_pos", minimalPosText);

    // An optional second formula turns the workbench into an equivalence
    // check; the first differing row is the witness.
    const std::string second = req.text("formula2", "");
    if (!second.empty()) {
        bool equivalent = false;
        std::string witness;
        if (!infinit::discrete::booleanEquivalent(formula, second, &equivalent,
                                                  &witness, &error)) {
            return codedFailure("bad_expression");
        }
        addStep(r, "step.title.discrete_boolean_equivalence",
                Sym(equivalent ? "equivalent"
                               : "not equivalent; counterexample " + witness),
                "step.note.discrete_boolean_equivalence");
        addCheck(r, "check.discrete_boolean_equivalent", equivalent, "", "{}",
                 equivalent ? "" : witness);
        plain << (equivalent ? ", second formula equivalent"
                             : ", second formula differs at " + witness);
        r.functions.push_back("formula2: " + second);
    }

    answerText(r, plain.str(),
               "\\text{" + classification + "},\\quad \\mathrm{DNF} = " +
                   (dnf.empty() ? std::string("\\bot") : dnf));
    addCheck(r, "check.definition_applies", !table.outputs.empty());
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
