// Fragment of topics_discrete.cpp — compiled in the same translation unit, so
// linkage and behavior are unchanged.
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
    addStep(r, "step.title.assemble_the_answer", Sym("DNF: " + dnf),
            "step.note.standard_definition");
    std::ostringstream plain;
    plain << classification << " (" << table.outputs.size() << " rows)";
    if (!dnf.empty()) plain << ", DNF = " << dnf;
    answerText(r, plain.str(),
               "\\text{" + classification + "},\\quad \\mathrm{DNF} = " +
                   (dnf.empty() ? std::string("\\bot") : dnf));
    addCheck(r, "check.definition_applies", !table.outputs.empty());
    return r;
}

