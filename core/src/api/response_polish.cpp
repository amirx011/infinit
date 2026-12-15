// Infinit Lab — JSON API request handling: response_polish implementation.
// SPDX-License-Identifier: Apache-2.0

#include "api/internal.hpp"

using namespace api_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace api_detail {

void polish(ode::Result& r) {
    auto fix = [](ode::Ex& e) {
        if (!e) return;
        try {
            ode::Ex s = ode::simplifyStrong(e);
            if (s) e = s;
        } catch (...) {
        }
    };
    // A value that came out of a double reaches the result as a raw rational
    // such as 8443681/11034640.  That is numerical noise, not information, so
    // show the decimal the computation actually meant.
    auto tidyValue = [](ode::Ex& e) {
        if (!e || !e->isNum()) return;
        if (std::llabs(e->num.d) <= 1000) return;
        e = ode::Fn("decimal", {e, ode::Num(12)});
    };
    fix(r.solution);
    fix(r.explicitY);
    fix(r.paramX);
    fix(r.paramY);
    fix(r.orthogonal);
    fix(r.trajectory);
    for (auto& e : r.singular) fix(e);
    for (auto& e : r.familyBranches) fix(e);
    tidyValue(r.value);
    tidyValue(r.valueA);
    tidyValue(r.valueB);
    tidyValue(r.valueAt);
}

ode::Result handle(const JVal& req) {
    ode::Result r = handleRaw(req);
    const std::string mode = req.str("mode", "ode");
    if (mode != "parse") {
        const ode::Ex before = r.solution;
        const bool canonical = mode == "general";
        if (r.typeId != "factored" && !canonical) polish(r);
        // The final displayed step is the answer; keep them in step when the
        // polish improved it.
        if (before && r.solution && !r.steps.empty() && r.steps.back().math &&
            ode::toPlain(r.steps.back().math) == ode::toPlain(before))
            r.steps.back().math = r.solution;
    }
    if (mode == "parse") return r;
    std::string text;
    std::string indep = req.str("x", "x");
    if (mode == "taylor" || mode == "optimize" || mode == "behaviour" ||
        mode == "envelope" || mode == "orthogonal" || mode == "oblique" ||
        mode == "derivative" || mode == "integral" || mode == "integral_apps" ||
        mode == "limit" || mode == "continuity" || mode == "tangent" ||
        mode == "mvt" || mode == "cauchy" || mode == "lhopital" ||
        mode == "partial" || mode == "series" || mode == "solve") {
        text = req.str("input");
    } else if (mode == "topic") {
        text = req.str("f");
        if (text.empty()) text = req.str("F");
        indep = "x";
    } else {
        return r;
    }
    if (text.empty()) return r;
    try {
        ode::Ex parsed = (mode == "topic")
                             ? ode::parseExpr(text)
                             : ode::parseODEExpr(text, indep, nullptr, {indep, "e", "pi"});
        const std::string canonical = ode::toPlain(parsed);
        if (!sameIgnoringWhitespace(canonical, text)) r.interpretedAs = canonical;
    } catch (...) {
        // The solver already reported the parse failure; no notice to add.
    }
    return r;
}

std::string errorJson(const std::string& code, const std::string& detail) {
    std::string out = "{\"ok\":false,\"mode\":\"ode\"";
    if (!code.empty()) out += ",\"error_code\":" + q(code);
    if (!detail.empty()) out += ",\"error_detail\":" + q(detail);
    out += "}";
    return out;
}

} // namespace api_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif
