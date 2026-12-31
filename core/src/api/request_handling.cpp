// infinit — JSON API request handling: request_handling implementation.
// SPDX-License-Identifier: Apache-2.0

#include "api/internal.hpp"
#include "calc_kernel/ir/human_parser.hpp"

#include <cerrno>
#include <cstdlib>

using namespace api_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace api_detail {

bool sameIgnoringWhitespace(std::string a, std::string b) {
    auto strip = [](std::string& s) {
        s.erase(std::remove_if(s.begin(), s.end(),
                               [](unsigned char c) { return std::isspace(c); }),
                s.end());
    };
    strip(a);
    strip(b);
    return a == b;
}

std::string trimCopy(const std::string& s) {
    size_t b = 0;
    size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

ode::Result handleRaw(const JVal& req) {
    std::string mode = req.str("mode", "ode");
    // A topic field named `mode` (for example linalg_projection's matrix
    // mode) overwrites the top-level dispatch key in the flat JSON request.
    // The presence of a `topic` name therefore selects the topic dispatcher
    // regardless of the incoming mode value.
    if (mode == "topic" || !req.str("topic").empty()) {
        ode::TopicRequest topic;
        topic.topic = req.str("topic");
        topic.lang = req.str("lang", "en");
        for (const auto& item : req.obj) {
            if (item.second.kind == JVal::Num) {
                topic.nums[item.first] = item.second.n;
            } else if (item.second.kind == JVal::Str) {
                topic.strs[item.first] = item.second.s;
                // A number sent as text ("0.1" instead of 0.1) must not be
                // silently replaced by the topic default. Parse without
                // throwing: a topic field is usually text such as "en" or a
                // matrix, and an exception escaping the C ABI aborts the app
                // when the Flutter embedder interposes the unwinder.
                const std::string& raw = item.second.s;
                const char* begin = raw.c_str();
                char* end = nullptr;
                errno = 0;
                const double value = std::strtod(begin, &end);
                if (end != begin && *end == '\0' && errno != ERANGE &&
                    std::isfinite(value))
                    topic.nums[item.first] = value;
            }
        }
        return ode::solveTopic(topic);
    }

    if (mode == "format") {
        // Project-syntax text -> display LaTeX, without parsing or
        // simplifying it.  The handwriting corpus labels an edited reading
        // with this: `parse` would turn "2+3" into "5", which is a different
        // expression from the one the user confirmed.
        ode::Result r;
        r.mode = "format";
        r.typeId = "format";
        const std::string input = req.str("input");
        r.latex = ode::toLatexText(input);
        r.ok = !r.latex.empty();
        if (!r.ok) r.errorCode = "invalid_expression";
        return r;
    }
    if (mode == "latex") {
        // Scanner LaTeX -> project syntax. The app uses this mode for the
        // editable expression field and for reviewed readings.
        ode::Result r;
        r.mode = "latex";
        r.typeId = "latex";
        ode::LatexConv conv = ode::latexToExpr(req.str("input"));
        r.ok = conv.ok;
        r.expr = conv.expr;
        r.note = conv.note;
        r.variable = conv.variable.empty() ? req.str("x", "x") : conv.variable;
        if (!conv.ok) {
            r.error = conv.error;
            r.errorCode = conv.error.rfind("unsupported", 0) == 0 ? "unsupported"
                                                                  : "bad_latex";
        }
        return r;
    }
    if (mode == "general") {
        // Architecture 2: the universal field is answered by the general
        // calculator kernel.  The kernel owns the exact policy; this adapter
        // only projects its JSON onto the existing Result contract so the
        // workbenches keep one renderer.
        ode::Result r;
        r.mode = "solve";
        r.variable = req.str("x", "x");
        if (r.variable.empty()) r.variable = "x";
        r.engine = "calc_kernel/2";
        const std::string input = req.str("input");
        if (input.empty()) {
            r.errorCode = "bad_expression";
            return r;
        }
        const std::string request =
            "{\"expression\":" + q(input) +
            ",\"action\":\"auto\",\"mode\":\"strict_exact\",\"x\":" +
            q(r.variable) + "}";
        const char* raw = calc_kernel_eval_json(request.c_str());
        std::string response = raw ? raw : "";
        if (raw) calc_kernel_free_string(raw);
        JVal k;
        try {
            JsonParser p(response);
            k = p.value();
        } catch (...) {
            r.errorCode = "unavailable";
            r.error = "the kernel returned an invalid response";
            return r;
        }
        if (k.kind != JVal::Obj) {
            r.errorCode = "unavailable";
            r.error = "the kernel returned no response";
            return r;
        }
        const bool ok = k.boolean("ok");
        const bool closed = k.boolean("closed_form", true);
        const std::string kind = k.str("kind");
        const std::string action = k.str("action");
        r.method = action;
        // The kernel speaks in actions; the renderer and the solution plans
        // key on the established workbench type ids.
        if (kind == "solve") r.typeId = "equation";
        else if (kind == "simplify") r.typeId = "expression";
        else if (kind == "integrate") r.typeId = "integral";
        else if (kind == "differentiate") r.typeId = "derivative";
        else if (kind == "limit") r.typeId = "limit";
        else if (kind == "sum") r.typeId = "series";
        else if (kind == "factor") r.typeId = "factored";
        else if (kind == "matrix") r.typeId = "matrix";
        else r.typeId = kind.empty() ? "expression" : kind;
        if (!ok) {
            const std::string code = k.str("diagnostic_code", "unavailable");
            r.errorCode = code.rfind("exact.no_closed_form", 0) == 0 ? "no_closed_form" : code;
            const std::string kernelError = k.str("error");
            r.error = kernelError.empty()
                          ? (r.errorCode == "no_closed_form" ? "no closed form" : r.errorCode)
                          : kernelError;
            return r;
        }
        if (const JVal* steps = k.get("steps"); steps && steps->kind == JVal::Arr) {
            for (const auto& s : steps->arr) {
                if (s.kind != JVal::Obj) continue;
                ode::Step st;
                st.title = s.str("title");
                st.note = s.str("note");
                const std::string stepLatex = s.str("latex");
                if (!stepLatex.empty()) {
                    try {
                        ode::LatexConv conv = ode::latexToExpr(stepLatex);
                        if (conv.ok && !conv.expr.empty()) {
                            st.math = ode::parseODEExpr(conv.expr, r.variable, nullptr,
                                                        {r.variable, "e", "pi"});
                        }
                    } catch (...) {
                    }
                }
                r.steps.push_back(st);
            }
        }
        if (const JVal* fs = k.get("finite_solutions");
            fs && fs->kind == JVal::Arr) {
            for (const auto& v : fs->arr) {
                if (v.kind != JVal::Str) continue;
                try {
                    r.roots.push_back(ode::parseODEExpr(
                        v.s, r.variable, nullptr, {r.variable, "e", "pi"}));
                } catch (...) {}
            }
        }
        if (!r.roots.empty()) {
            r.solution = r.roots.front();
            r.normalized = r.roots.front();
            r.typeId = "equation";
            r.closedForm = closed;
            r.ok = true;
            return r;
        }
        const std::string result = k.str("result_expr");
        if (!closed) {
            r.errorCode = "no_closed_form";
            r.error = "no closed form";
            return r;
        }
        if (result == "\\varnothing") {
            r.errorCode = "no_real_roots";
            r.error = "no real solution";
            r.typeId = "equation";
            return r;
        }
        if (kind == "matrix" && result.size() > 1 && result.front() == '[') {
            // Matrices travel as their literal form; the renderer keys on
            // type_id and prints the grid, not a scalar expression.
            r.solution = ode::Sym(result);
            r.normalized = r.solution;
            r.solutionLatex = k.str("result_latex");
            r.typeId = "matrix";
            r.ok = true;
            r.closedForm = true;
            return r;
        }
        const std::string set = k.str("solution_set");
        if (!set.empty()) {
            // Image sets and inequalities are descriptions of a set, not a
            // single expression: keep the kernel's text and its LaTeX.
            r.solution = ode::Sym(result);
            r.normalized = r.solution;
            r.solutionLatex = k.str("result_latex", set);
            r.typeId = "equation";
            r.ok = true;
            r.closedForm = true;
            return r;
        }
        try {
            r.solution = ode::parseODEExpr(result, r.variable, nullptr,
                                           {r.variable, "e", "pi"});
            r.normalized = r.solution;
            r.ok = true;
            r.closedForm = true;
        } catch (...) {
            r.solution = ode::Sym(set.empty() ? result : set);
            r.normalized = r.solution;
            r.solutionLatex = k.str("result_latex", set);
            r.ok = true;
            r.closedForm = true;
            r.typeId = "equation";
        }
        return r;
    }
    if (mode == "parse") {
        ode::Result r;
        r.mode = "parse";
        r.typeId = "parse";
        r.variable = req.str("x", "x");
        try {
            ode::Ex parsed = ode::parseODEExpr(req.str("input"), r.variable, nullptr,
                                               {r.variable, "e", "pi"});
            r.normalized = parsed;
            r.solution = parsed;
            const std::string canonical = ode::toPlain(parsed);
            if (!sameIgnoringWhitespace(canonical, req.str("input")))
                r.interpretedAs = canonical;
            r.ok = true;
        } catch (const std::exception& e) {
            ode::setFailure(r, req.str("lang", "en") != "fa", e);
        }
        return r;
    }
    if (mode == "wronskian") {
        std::vector<std::string> fns;
        if (const JVal* arr = req.get("functions")) {
            if (arr->kind == JVal::Arr) {
                for (auto& v : arr->arr)
                    if (v.kind == JVal::Str) fns.push_back(v.s);
            } else if (arr->kind == JVal::Str) {
                fns.push_back(arr->s);
            }
        }
        return ode::solveWronskian(fns, req.str("x", "x"), req.str("lang", "en"));
    }
    if (mode == "integral") {
        auto strList = [&](const char* key) {
            std::vector<std::string> out;
            if (const JVal* a = req.get(key)) {
                if (a->kind == JVal::Arr)
                    for (auto& v : a->arr)
                        if (v.kind == JVal::Str) out.push_back(v.s);
                if (a->kind == JVal::Str) out.push_back(a->s);
            }
            return out;
        };
        std::vector<std::string> vars = strList("vars");
        if (vars.empty()) {
            const int dim = intArg(req, "dimension", 1, 1, 3);
            static const char* defaults[] = {"x", "y", "z"};
            for (int i = 0; i < dim; ++i) vars.push_back(defaults[i]);
        }
        std::vector<std::string> lower = strList("lower");
        std::vector<std::string> upper = strList("upper");
        if (lower.size() < vars.size()) lower.resize(vars.size(), "0");
        if (upper.size() < vars.size()) upper.resize(vars.size(), "1");
        return ode::integrateMulti(req.str("input"), vars, req.boolean("definite", false), lower,
                                   upper, req.str("lang", "en"));
    }
    if (mode == "limit") {
        return ode::limitExpression(req.str("input"), req.str("x", "x"), req.str("point", "0"),
                                    req.str("side", "both"), req.str("lang", "en"));
    }
    if (mode == "continuity") {
        return ode::continuityExpression(req.str("input"), req.str("x", "x"),
                                         req.str("point", "0"), req.str("lang", "en"));
    }
    if (mode == "derivative") {
        // Bounds are enforced by the engine, which answers with the
        // `derivative_order` code.  Clamping here would silently turn
        // order 11 into order 10 and report a success.
        const int order = intArg(req, "order", 1,
                                 std::numeric_limits<int>::min(),
                                 std::numeric_limits<int>::max());
        return ode::derivativeExpression(req.str("input"), req.str("x", "x"), order,
                                         req.str("lang", "en"));
    }
    if (mode == "orthogonal") {
        return ode::solveOrthogonal(req.str("input"), req.str("c", "c"),
                                    req.str("x", "x"), req.str("y", "y"),
                                    req.str("lang", "en"));
    }
    if (mode == "oblique") {
        return ode::solveOblique(req.str("input"), req.str("c", "c"),
                                 numberArg(req, "angle", 45.0), req.str("x", "x"),
                                 req.str("y", "y"), req.str("lang", "en"));
    }
    if (mode == "envelope") {
        return ode::solveEnvelope(req.str("input"), req.str("c", "c"),
                                  req.boolean("orthogonal", false),
                                  req.str("x", "x"), req.str("y", "y"),
                                  req.str("lang", "en"));
    }
    // ------------------------------------------- calculus extensions
    if (mode == "taylor") {
        const int order = intArg(req, "order", 4, 0, 30);
        return ode::taylorSeries(req.str("input"), req.str("x", "x"), numberArg(req, "a", 0.0),
                                 order, req.str("lang", "en"));
    }
    if (mode == "integral_apps") {
        return ode::integralApplication(req.str("kind", "area"), req.str("input"),
                                        req.str("g", ""), req.str("x", "x"),
                                        numberArg(req, "a", 0.0), numberArg(req, "b", 1.0),
                                        req.str("axis", "x"), req.str("lang", "en"));
    }
    if (mode == "partial") {
        auto textList = [&](const char* key) {
            std::vector<std::string> out;
            if (const JVal* v = req.get(key)) {
                if (v->kind == JVal::Str) {
                    std::string s = v->s;
                    for (char& ch : s) if (ch == ',') ch = ' ';
                    std::istringstream in(s);
                    std::string token;
                    while (in >> token) out.push_back(token);
                } else if (v->kind == JVal::Arr) {
                    for (auto& item : v->arr)
                        if (item.kind == JVal::Str) out.push_back(item.s);
                }
            }
            return out;
        };
        auto numberList = [&](const char* key) {
            std::vector<double> out;
            if (const JVal* v = req.get(key)) {
                if (v->kind == JVal::Str) {
                    std::string s = v->s;
                    for (char& ch : s) if (ch == ',') ch = ' ';
                    std::istringstream in(s);
                    double value = 0;
                    while (in >> value) out.push_back(value);
                } else if (v->kind == JVal::Arr) {
                    for (auto& item : v->arr)
                        if (item.kind == JVal::Num) out.push_back(item.n);
                }
            }
            return out;
        };
        return ode::partialDerivatives(req.str("input"), textList("vars"), numberList("point"),
                                       numberList("direction"), req.str("lang", "en"));
    }
    if (mode == "series") {
        const int start = intArg(req, "start", 1, 0, 100000);
        return ode::seriesAnalysis(req.str("input"), req.str("n", "n"), start,
                                   req.str("lang", "en"));
    }
    if (mode == "pde") {
        std::string input = req.str("input");
        if (const JVal* env = req.get("env")) {
            std::string expanded;
            if (!calc_kernel::expandSessionEnvJson(input,
                                                   api_detail::jvalToJson(*env),
                                                   &expanded)) {
                ode::Result r;
                r.mode = "pde";
                r.errorCode = "bad_environment";
                r.error = "env must contain variables and functions";
                return r;
            }
            input = std::move(expanded);
        }
        return ode::solvePDE(input, req.str("lang", "en"));
    }
    // ------------------------------------------- applications of the derivative
    if (mode == "behaviour" || mode == "optimize") {
        const double lo = numberArg(req, "xmin", mode == "optimize" ? -5.0 : -10.0);
        const double hi = numberArg(req, "xmax", mode == "optimize" ? 5.0 : 10.0);
        if (mode == "optimize") {
            return ode::optimiseFunction(req.str("input"), req.str("x", "x"), lo, hi,
                                         req.str("lang", "en"));
        }
        return ode::analyseFunction(req.str("input"), req.str("x", "x"), lo, hi,
                                    req.str("lang", "en"));
    }
    if (mode == "tangent") {
        return ode::tangentAndNormal(req.str("input"), req.str("x", "x"), req.str("at", "1"),
                                     req.str("lang", "en"));
    }
    if (mode == "related_rates") {
        // A missing numeric field stays NaN, which keeps the answer symbolic.
        auto optionalNumber = [&](const char* key) -> double {
            if (const JVal* v = req.get(key)) {
                if (v->kind == JVal::Num && std::isfinite(v->n)) return v->n;
            }
            return std::numeric_limits<double>::quiet_NaN();
        };
        return ode::relatedRates(req.str("input"), req.str("var", "x"), req.str("rate_var", "y"),
                                 req.str("t", "t"), optionalNumber("q_value"),
                                 optionalNumber("w_value"), optionalNumber("given_rate"),
                                 req.str("lang", "en"));
    }
    if (mode == "mvt") {
        return ode::meanValueTheorems(req.str("input"), req.str("x", "x"),
                                      numberArg(req, "a", 0.0), numberArg(req, "b", 1.0),
                                      req.str("lang", "en"));
    }
    if (mode == "cauchy") {
        return ode::cauchyMeanValue(req.str("input"), req.str("g", "x^2"), req.str("x", "x"),
                                    numberArg(req, "a", 0.0), numberArg(req, "b", 1.0),
                                    req.str("lang", "en"));
    }
    if (mode == "lhopital") {
        return ode::lhopitalLimit(req.str("input"), req.str("g", "x"), req.str("x", "x"),
                                  req.str("point", "0"), req.str("lang", "en"));
    }
    ode::OdeOptions opt;
    opt.x = req.str("x", "x");
    opt.y = req.str("y", "y");
    opt.particular = req.str("particular");
    opt.lang = req.str("lang", "en");
    std::string input = req.str("input");
    if (const JVal* env = req.get("env")) {
        // A differential equation is the one workbench path that still takes
        // bare text.  Expand the notebook session first so `a := 2` and
        // `f(x) := x^2` reach the ODE solver instead of staying symbolic.
        std::string expanded;
        if (!calc_kernel::expandSessionEnvJson(input, api_detail::jvalToJson(*env),
                                               &expanded)) {
            ode::Result r;
            r.mode = "ode";
            r.errorCode = "bad_environment";
            r.error = "env must contain variables and functions";
            return r;
        }
        input = std::move(expanded);
    }
    ode::Result r = ode::solveODE(input, opt);
    // docs/engine/api.md promises the independent variable on every ODE answer; the
    // solver works on opt.x but does not copy it back.
    if (r.variable.empty()) r.variable = opt.x;
    return r;
}

} // namespace api_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

// Answers leave the engine in their shortest readable form, so the UI never
// shows (x^2-1)/(x-1) where x+1 is meant.
