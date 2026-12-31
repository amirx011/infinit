// infinit — JSON API request handling: result_json implementation.
// SPDX-License-Identifier: Apache-2.0

#include "api/internal.hpp"

using namespace api_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace api_detail {

std::string exJson(const ode::Ex& e) {
    if (!e) return "null";
    return "{\"plain\":" + q(ode::toPlain(e)) + ",\"pretty\":" + q(ode::toPretty(e)) +
           ",\"latex\":" + q(ode::toLatex(e)) + "}";
}

std::string exArrayJson(const std::vector<ode::Ex>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        out += exJson(v[i]);
    }
    out += "]";
    return out;
}

std::string strArrayJson(const std::vector<std::string>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        out += q(v[i]);
    }
    out += "]";
    return out;
}

// Parallel array to `functions`: a LaTeX rendering for entries that are
// formulas.  Prose and fixed-width tables get an empty string and are still
// rendered as text by the client.
std::string mathArrayLatexJson(const std::vector<std::string>& v) {
    std::string out = "[";
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) out += ",";
        out += ode::isMathLine(v[i]) ? q(ode::toLatexLine(v[i])) : q("");
    }
    out += "]";
    return out;
}

// The result of one workbench run, as JSON.
//
// Every top-level key is always present, even when the run left it empty or
// null.  The app and the SymPy oracle address these keys directly, and the
// public contract in docs/engine/api.md documents them: dropping `solution`,
// `error_code` or `has_numeric` to save a few bytes changes how a caller reads
// an answer.  Only nested step/check extras that were already conditional stay
// conditional.
std::string resultJson(const ode::Result& r) {
    std::ostringstream o;
    o << "{";
    bool first = true;
    auto put = [&](const char* key, const std::string& json) {
        if (!first) o << ",";
        first = false;
        o << q(key) << ":" << json;
    };
    auto text = [&](const char* key, const std::string& value) {
        put(key, q(value));
    };
    auto expr = [&](const char* key, const ode::Ex& value) {
        put(key, value ? exJson(value) : "null");
    };
    auto exprs = [&](const char* key, const std::vector<ode::Ex>& values) {
        put(key, exArrayJson(values));
    };
    auto texts = [&](const char* key, const std::vector<std::string>& values) {
        put(key, strArrayJson(values));
    };
    auto flag = [&](const char* key, bool value) {
        put(key, value ? "true" : "false");
    };

    flag("ok", r.ok);
    text("mode", r.mode);
    text("type_id", r.typeId);
    text("type_fa", r.typeFa.empty() && !r.typeId.empty() ? ode::typeNameFa(r.typeId)
                                                         : r.typeFa);
    text("type_en", ode::typeNameEn(r.typeId));
    texts("also_forms", r.alsoForms);
    text("method", r.method);
    put("variable", q(r.variable));
    put("order", std::to_string(r.order));
    put("engine", q(r.engine));
    text("error", r.error);
    text("error_code", r.errorCode);
    if (isJsonObjectText(r.errorParams)) put("error_params", r.errorParams);
    text("error_detail", r.errorDetail);
    if (r.hasErrorPoint) put("error_point", numJson(r.errorPoint));
    else put("error_point", "null");
    text("interpreted_as", r.interpretedAs);
    text("interpreted_as_latex", r.interpretedAs.empty()
                                     ? std::string()
                                     : ode::toLatexText(r.interpretedAs));
    text("expr", r.expr);
    text("note", r.note);
    // Only `format` fills this; every other mode leaves it empty so clients
    // can use it without checking the mode.
    text("latex", r.latex);
    // A failed run is an honest refusal, never a closed-form answer.  Some
    // handlers leave the Result default (true) on their failure path, so the
    // wire contract compares `ok` as well: unsupported inputs must report
    // `closed_form = false` alongside their stable `error_code`.
    flag("closed_form", r.ok && r.closedForm);
    put("time_ms", std::to_string(r.timeMs));
    expr("normalized", r.normalized);
    // `solution` is part of the wire contract even when a run has none: the
    // app and the Python oracle read it directly and expect null, not a
    // missing key.
    if (r.solution && !r.solutionLatex.empty()) {
        put("solution", "{\"plain\":" + q(ode::toPlain(r.solution)) +
                        ",\"pretty\":" + q(ode::toPretty(r.solution)) +
                        ",\"latex\":" + q(r.solutionLatex) + "}");
    } else {
        put("solution", r.solution ? exJson(r.solution) : "null");
    }
    exprs("roots", r.roots);
    flag("is_explicit", r.isExplicit);
    expr("explicit_y", r.explicitY);
    expr("param_x", r.paramX);
    expr("param_y", r.paramY);
    put("param_name", q(r.paramName));
    flag("param_singular", r.paramSingular);
    exprs("singular", r.singular);
    expr("wronskian", r.wronskian);
    flag("independent", r.independent);
    exprs("envelope", r.envelope);
    expr("orthogonal", r.orthogonal);
    flag("orthogonal_explicit", r.orthogonalExplicit);
    expr("orthogonal_slope", r.orthogonalSlope);
    expr("trajectory", r.trajectory);
    flag("trajectory_explicit", r.trajectoryExplicit);
    expr("trajectory_slope", r.trajectorySlope);
    put("trajectory_angle", numJson(r.trajectoryAngle));
    text("trajectory_mode", r.trajectoryMode);
    exprs("family_branches", r.familyBranches);
    // The two arrays are parallel, and clients index them together, so they
    // are always present; an empty family is an empty pair, not a missing key.
    put("functions", strArrayJson(r.functions));
    put("functions_latex", mathArrayLatexJson(r.functions));
    text("family", r.family);

    // limits and continuity
    text("point", r.point);
    if (!r.point.empty()) text("point_latex", ode::toLatexText(r.point));
    else text("point_latex", std::string());
    put("side", q(r.side));
    flag("limit_exists", r.limitExists);
    flag("limit_infinite", r.limitInfinite);
    put("limit_sign", std::to_string(r.limitSign));
    flag("left_exists", r.leftExists);
    flag("right_exists", r.rightExists);
    flag("left_infinite", r.leftInfinite);
    flag("right_infinite", r.rightInfinite);
    put("left_sign", std::to_string(r.leftSign));
    put("right_sign", std::to_string(r.rightSign));
    expr("left_value", r.leftValue);
    expr("right_value", r.rightValue);
    flag("value_defined", r.valueDefined);
    expr("value_at", r.valueAt);
    flag("continuous", r.continuous);
    text("discontinuity", r.discontinuity);
    texts("laws", r.laws);

    // calculus extras
    put("dimension", std::to_string(r.dimension));
    flag("definite", r.definite);
    flag("implicit", r.implicit);
    flag("improper", r.improper);
    flag("divergent", r.divergent);
    texts("singularities", r.singularities);
    bool verified = r.ok && r.verified;
    for (const auto& c : r.checks)
        if (!c.ok) verified = false;
    flag("verified", verified);
    // A non-finite numeric value would serialise as a bare inf/nan token and
    // break every consumer's JSON parser, so it is advertised as absent.
    const bool finiteNumeric = r.hasNumeric && std::isfinite(r.numericValue);
    // `has_numeric: false` is meaningful (the answer has no numeric value);
    // omitting the key would make a reader fall back to a different default.
    put("has_numeric", finiteNumeric ? "true" : "false");
    put("numeric_value", finiteNumeric ? numJson(r.numericValue) : "null");
    texts("vars", r.vars);
    texts("lower", r.lower);
    texts("upper", r.upper);

    std::string stepsJson = "[";
    for (size_t i = 0; i < r.steps.size(); ++i) {
        if (i) stepsJson += ",";
        const auto& s = r.steps[i];
        std::ostringstream so;
        so << "{\"title\":" << q(s.title) << ",\"note\":" << q(s.note)
           << ",\"math\":" << exJson(s.math);
        std::string noteMath = s.noteMath;
        if (noteMath.empty() && !s.note.empty() && ode::isMathLine(s.note))
            noteMath = ode::toLatexLine(s.note);
        // A step with no note at all still gets the generic teaching sentence
        // for its title, so every step explains itself.
        std::string noteKey = s.noteKey;
        if (noteKey.empty() && s.note.empty() && noteMath.empty()) {
            if (const char* hint = ode::stepHintKey(s.titleKey)) noteKey = hint;
        }
        if (!s.titleKey.empty()) so << ",\"title_key\":" << q(s.titleKey);
        if (!noteKey.empty()) so << ",\"note_key\":" << q(noteKey);
        if (isJsonObjectText(s.params)) so << ",\"params\":" << s.params;
        if (!noteMath.empty()) so << ",\"note_math\":" << q(noteMath);
        if (noteMath.empty() && s.note.find('\n') != std::string::npos) {
            // A mixed note (prose next to formulas) cannot live in one LaTeX
            // block, so the UI gets every line with its own formula when the
            // line has one.
            so << ",\"note_lines\":[";
            size_t start = 0;
            bool firstLine = true;
            while (start <= s.note.size()) {
                size_t end = s.note.find('\n', start);
                if (end == std::string::npos) end = s.note.size();
                std::string line = s.note.substr(start, end - start);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!firstLine) so << ",";
                firstLine = false;
                std::string latex =
                    ode::isMathLine(line) ? ode::toLatexLine(line) : std::string();
                so << "{\"text\":" << q(line) << ",\"latex\":" << q(latex) << "}";
                if (end == s.note.size()) break;
                start = end + 1;
            }
            so << "]";
        }
        so << "}";
        stepsJson += so.str();
    }
    stepsJson += "]";
    put("steps", stepsJson);

    std::string checksJson = "[";
    for (size_t i = 0; i < r.checks.size(); ++i) {
        if (i) checksJson += ",";
        const auto& c = r.checks[i];
        std::ostringstream co;
        co << "{\"name\":" << q(c.name) << ",\"ok\":" << (c.ok ? "true" : "false")
           << ",\"detail\":" << q(c.detail);
        std::string detailMath = c.detailMath;
        if (detailMath.empty() && !c.detail.empty() && ode::isMathLine(c.detail))
            detailMath = ode::toLatexLine(c.detail);
        if (!c.nameKey.empty()) co << ",\"name_key\":" << q(c.nameKey);
        if (!c.detailKey.empty()) co << ",\"detail_key\":" << q(c.detailKey);
        if (isJsonObjectText(c.params)) co << ",\"params\":" << c.params;
        if (!detailMath.empty()) co << ",\"detail_math\":" << q(detailMath);
        co << "}";
        checksJson += co.str();
    }
    checksJson += "]";
    put("checks", checksJson);

    // Warnings are part of the contract (callers assert on an empty list), so
    // the key stays even when there is nothing to report.
    put("warnings", strArrayJson(r.warnings));
    texts("assumptions", r.assumptions);

    // applications of the derivative
    expr("derivative", r.derivative);
    expr("second_derivative", r.secondDerivative);
    expr("value", r.value);
    expr("slope", r.slope);
    expr("tangent", r.tangent);
    expr("normal", r.normal);
    expr("tangent_slope", r.tangentSlope);
    expr("normal_slope", r.normalSlope);
    expr("value_a", r.valueA);
    expr("value_b", r.valueB);
    expr("maximum", r.maximum);
    expr("minimum", r.minimum);
    expr("maximum_at", r.maximumAt);
    expr("minimum_at", r.minimumAt);
    expr("function_f", r.functionF);
    expr("function_g", r.functionG);
    flag("hypotheses_continuous", r.hypothesesContinuous);
    flag("hypotheses_differentiable", r.hypothesesDifferentiable);
    flag("rolle_applies", r.rolleApplies);
    exprs("points", r.points);
    exprs("point_values", r.pointValues);
    expr("function_value_a", r.functionValueA);
    expr("function_value_b", r.functionValueB);

    auto pointsJson = [](const std::vector<ode::CriticalPointView>& pts) {
        std::string out = "[";
        for (size_t i = 0; i < pts.size(); ++i) {
            if (i) out += ",";
            out += "{\"x\":" + exJson(pts[i].x) + ",\"value\":" + exJson(pts[i].value) +
                   ",\"kind\":" + q(pts[i].kind) + "}";
        }
        out += "]";
        return out;
    };
    put("critical", pointsJson(r.critical));
    put("candidates", pointsJson(r.candidates));
    put("inflections", pointsJson(r.inflections));

    {
        std::string piecesJson = "[";
        for (size_t i = 0; i < r.pieces.size(); ++i) {
            if (i) piecesJson += ",";
            const auto& p = r.pieces[i];
            std::ostringstream po;
            po << "{\"lo\":" << numJson(p.lo) << ",\"hi\":" << numJson(p.hi)
               << ",\"lo_inf\":" << (p.loInfinite ? "true" : "false")
               << ",\"hi_inf\":" << (p.hiInfinite ? "true" : "false")
               << ",\"sign\":" << p.sign << ",\"trend\":" << q(p.trend) << "}";
            piecesJson += po.str();
        }
        piecesJson += "]";
        put("pieces", piecesJson);
    }

    // asymptotes and curve sketching
    texts("asymptotes", r.asymptotes);
    exprs("x_intercepts", r.xIntercepts);
    expr("y_intercept", r.yIntercept);
    flag("has_y_intercept", r.hasYIntercept);
    texts("sketch", r.sketch);

    // Taylor / Maclaurin
    expr("polynomial", r.polynomial);
    expr("remainder", r.remainder);
    exprs("coefficients", r.coefficients);

    // definite-integral applications
    expr("integrand", r.integrand);
    text("application", r.application);

    // partial derivatives
    {
        std::string partialsJson = "[";
        for (size_t i = 0; i < r.partials.size(); ++i) {
            if (i) partialsJson += ",";
            partialsJson += "{\"label\":" + q(r.partials[i].label) +
                            ",\"value\":" + exJson(r.partials[i].value) + "}";
        }
        partialsJson += "]";
        put("partials", partialsJson);
    }
    exprs("gradient", r.gradient);
    expr("laplacian", r.laplacian);
    expr("directional", r.directional);
    expr("function_value", r.functionValue);
    text("point_label", r.pointLabel);

    // series convergence
    text("series_verdict", r.seriesVerdict);
    text("series_test", r.seriesTest);
    flag("converges", r.converges);
    expr("series_sum", r.seriesSum);
    put("partial_sum", numJson(r.partialSum));
    put("partial_sums", numArrayJson(r.partialSums));

    flag("numeric_only", r.numericOnly);
    text("numeric_rhs", r.numericRhs);
    text("numeric_rhs_latex", r.numericRhs.empty()
                                  ? std::string()
                                  : ode::toLatexText(r.numericRhs));
    text("numeric_note", r.numericNote);
    if (isJsonObjectText(r.numericNoteParams)) put("numeric_note_params", r.numericNoteParams);
    {
        std::ostringstream tj;
        tj << "{\"method\":" << q(r.numericMethod)
           << ",\"steps\":" << r.numericSteps
           << ",\"rejected\":" << r.numericRejected
           << ",\"stiff\":" << (r.numericStiff ? "true" : "false")
           << ",\"error_estimate\":" << numJson(r.numericError)
           << ",\"x\":" << numArrayJson(r.trajectoryX)
           << ",\"y\":[";
        for (size_t i = 0; i < r.trajectoryY.size(); ++i) {
            if (i) tj << ",";
            tj << numArrayJson(r.trajectoryY[i]);
        }
        tj << "],\"events\":[";
        for (size_t i = 0; i < r.eventX.size(); ++i) {
            if (i) tj << ",";
            tj << "{\"x\":" << numJson(r.eventX[i])
               << ",\"y\":" << numArrayJson(i < r.eventY.size() ? r.eventY[i]
                                                                : std::vector<double>{})
               << ",\"name\":" << q(i < r.eventName.size() ? r.eventName[i]
                                                               : std::string())
               << "}";
        }
        tj << "]}";
        put("numeric_trajectory", tj.str());
    }

    o << "}";
    return o.str();
}

} // namespace api_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

// True when two spellings differ only by whitespace.  The interpretation
// notice is only useful when the parser actually changed something.
