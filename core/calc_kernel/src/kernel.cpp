// Infinit Lab — General Calculator pipeline orchestrator.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "internal.hpp"
#include "json.hpp"

#include "calc_kernel/core/registry.hpp"

#include <algorithm>
#include <cstdlib>

namespace calc_kernel {
namespace {

using detail::Ex;
using detail::ParsedInput;

std::string normaliseAction(std::string action) {
    std::transform(action.begin(), action.end(), action.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    if (action == "simplify" || action == "expand" || action == "factor" ||
        action == "partial_fractions" || action == "solve" ||
        action == "inequality" || action == "roots" || action == "differentiate" ||
        action == "integrate" || action == "limit" || action == "sum" ||
        action == "product" || action == "prime_factor" || action == "isprime" ||
        action == "gcd" || action == "lcm" || action == "matrix" || action == "ode" ||
        action == "comb" || action == "perm" || action == "crt" ||
        action == "modinv" || action == "stirling2" || action == "bell" ||
        action == "catalan" || action == "partition" || action == "recurrence" ||
        action == "truth_table" || action == "graph_shortest" ||
        action == "graph_mst" || action == "graph_maxflow" ||
        action == "graph_trees" || action == "bayes" ||
        action == "total_prob" || action == "binom_pmf" ||
        action == "binom_cdf" || action == "geom_pmf" || action == "geom_cdf" ||
        action == "negbinom_pmf" || action == "hypergeom_pmf" ||
        action == "poisson_pmf" || action == "poisson_cdf" ||
        action == "norm_pdf" || action == "norm_cdf" ||
        action == "norm_quantile" || action == "gamma_cdf" ||
        action == "beta_cdf" || action == "chi2_cdf" || action == "t_cdf" ||
        action == "f_cdf" || action == "describe" || action == "pearson" ||
        action == "spearman" || action == "linreg" || action == "ztest" ||
        action == "ttest1" || action == "ttest2" || action == "chisq_gof" ||
        action == "chisq_ind" || action == "anova" || action == "ci_mean" ||
        action == "markov" || action == "markov_power" ||
        action == "mgf_binom" || action == "moments")
        return action;
    return {};
}

std::string resolveAction(const SolveRequest& req, const ParsedInput& p) {
    std::string requested = normaliseAction(req.requested_action);
    if (!requested.empty()) return requested;

    if (p.is_call) {
        const std::string& c = p.call;
        if (c == "lim" || c == "limit") return "limit";
        if (c == "integral" || c == "integrate" || c == "int") return "integrate";
        if (c == "diff" || c == "derivative" || c == "differentiate") return "differentiate";
        if (c == "factor" || c == "factorize") return "factor";
        if (c == "apart" || c == "partial_fractions") return "partial_fractions";
        if (c == "expand") return "expand";
        if (c == "simplify") return "simplify";
        if (c == "solve" || c == "roots") return "solve";
        if (c == "sum" || c == "series") return "sum";
        if (c == "product") return "product";
        if (c == "prime_factor" || c == "factor_integer") return "prime_factor";
        if (c == "isprime") return "isprime";
        if (c == "gcd" || c == "lcm") return c;
        if (c == "det" || c == "inverse" || c == "rank" || c == "transpose" ||
            c == "multiply" || c == "product_matrix")
            return "matrix";
        if (c == "ode" || c == "dsolve") return "ode";
        if (c == "comb" || c == "perm" || c == "crt" || c == "modinv" ||
            c == "stirling2" || c == "bell" || c == "catalan" ||
            c == "partition" || c == "recurrence" || c == "truth_table" ||
            c == "graph_shortest" || c == "graph_mst" ||
            c == "graph_maxflow" || c == "graph_trees" || c == "bayes" ||
            c == "total_prob" || c == "binom_pmf" || c == "binom_cdf" ||
            c == "geom_pmf" || c == "geom_cdf" || c == "negbinom_pmf" ||
            c == "hypergeom_pmf" || c == "poisson_pmf" || c == "poisson_cdf" ||
            c == "norm_pdf" || c == "norm_cdf" || c == "norm_quantile" ||
            c == "gamma_cdf" || c == "beta_cdf" || c == "chi2_cdf" ||
            c == "t_cdf" || c == "f_cdf" || c == "describe" ||
            c == "pearson" || c == "spearman" || c == "linreg" ||
            c == "ztest" || c == "ttest1" || c == "ttest2" ||
            c == "chisq_gof" || c == "chisq_ind" || c == "anova" ||
            c == "ci_mean" || c == "markov" || c == "markov_power" ||
            c == "mgf_binom" || c == "moments")
            return c;
    }
    if (p.is_relation)
        return p.relation == "=" ? "solve" : "inequality";
    if (detail::hasTrig(p.expr)) return "simplify";
    return "simplify";
}

std::string describeKind(const SolveRequest& req) {
    return req.requested_action;
}

} // namespace

std::string evalJson(const std::string& request_json) {
    detail::Json request;
    std::string parse_error;
    if (!detail::parseJson(request_json, &request, &parse_error) || !request.isObject()) {
        return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
               "\"diagnostic_code\":\"calc.bad_request\",\"error\":" +
               detail::quoteJson(parse_error.empty() ? "request must be a JSON object" : parse_error) +
               ",\"next_actions\":[]}";
    }

    SolveRequest req;
    req.variable = request.str("x", request.str("variable", "x"));
    if (req.variable.empty()) req.variable = "x";
    req.requested_action = request.str("action", "auto");
    if (req.requested_action.empty()) req.requested_action = "auto";
    const std::string mode = request.str("mode", "strict_exact");
    req.context.mode = mode == "explicit_numeric" ? PrecisionMode::ExplicitNumeric
                                                   : PrecisionMode::StrictExact;

    std::string expression = request.str("expression", request.str("input", ""));

    // Decode the optional structured IR field.
    IRPtr input_ir;
    if (const detail::Json* irJson = request.get("ir")) {
        input_ir = irFromJson(detail::stringifyJson(*irJson), &parse_error);
        if (!input_ir) {
            return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
                   "\"diagnostic_code\":\"calc.bad_ir\",\"error\":" +
                   detail::quoteJson(parse_error) + ",\"next_actions\":[]}";
        }
    }

    if (input_ir) {
        req.input_ir = *input_ir;
        req.expression = irToExpression(input_ir);
        if (expression.empty()) expression = req.expression;
    } else if (!expression.empty()) {
        ParsedInput parsed = detail::parseInput(expression, req.variable);
        if (!parsed.ok) {
            return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
                   "\"diagnostic_code\":\"calc.bad_expression\",\"error\":" +
                   detail::quoteJson(parsed.error) + ",\"next_actions\":[]}";
        }
        IRPtr ir = detail::irFromExpr(parsed.expr);
        if (ir) req.input_ir = *ir;
    } else {
        return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
               "\"diagnostic_code\":\"calc.bad_request\",\"error\":\"missing expression\","
               "\"next_actions\":[]}";
    }
    req.expression = expression;

    ParsedInput parsed = detail::parseInput(expression, req.variable);
    req.requested_action = resolveAction(req, parsed);

    // The plugins are stateless, so one immutable registry serves every
    // request instead of rebuilding six heap objects per call.
    static const SolverRegistry registry = [] {
        SolverRegistry built;
        built.register_plugin(makeCalculusPlugin());
        built.register_plugin(makeSolvesetPlugin());
        built.register_plugin(makePolyAlgebraPlugin());
        built.register_plugin(makeTrigFuPlugin());
        built.register_plugin(makeNumberTheoryPlugin());
        built.register_plugin(makeDiscreteProbabilityPlugin());
        built.register_plugin(makeWorkbenchBridgePlugin());
        return built;
    }();

    SolveOutcome outcome;
    try {
        outcome = registry.dispatch(req);
    } catch (const std::exception& e) {
        outcome.handled = true;
        outcome.closed_form = false;
        outcome.numeric_only = false;
        outcome.diagnostic_code = "exact.unsupported";
        outcome.result_ir = req.input_ir;
        outcome.proof.steps.push_back({"Internal limit", "", e.what(), "calc.internal_limit"});
    } catch (...) {
        outcome.handled = true;
        outcome.closed_form = false;
        outcome.numeric_only = false;
        outcome.diagnostic_code = "exact.unsupported";
        outcome.result_ir = req.input_ir;
    }

    std::string out = "{";
    out += "\"ok\":" + std::string(outcome.handled ? "true" : "false");
    out += ",\"engine\":\"calc_kernel/2\"";
    out += ",\"action\":" + detail::quoteJson(req.requested_action);
    out += ",\"variable\":" + detail::quoteJson(req.variable);
    out += ",\"closed_form\":" + std::string(outcome.closed_form ? "true" : "false");
    out += ",\"numeric_only\":" + std::string(outcome.numeric_only ? "true" : "false");
    out += ",\"result_expr\":" + detail::quoteJson(outcome.result_expr);
    out += ",\"result_latex\":" + detail::quoteJson(outcome.result_latex);
    out += ",\"result_ir\":" + irToJson(std::make_shared<MathIRNode>(outcome.result_ir));
    out += ",\"finite_solutions\":[";
    for (size_t i = 0; i < outcome.finite_solutions.size(); ++i) {
        if (i) out += ",";
        out += detail::quoteJson(outcome.finite_solutions[i]);
    }
    out += "]";
    out += ",\"finite_solutions_latex\":[";
    for (size_t i = 0; i < outcome.finite_solutions_latex.size(); ++i) {
        if (i) out += ",";
        out += detail::quoteJson(outcome.finite_solutions_latex[i]);
    }
    out += "]";
    out += ",\"solution_set\":" + detail::quoteJson(outcome.solution_set);
    out += ",\"diagnostic_code\":" + detail::quoteJson(outcome.diagnostic_code);
    out += ",\"next_actions\":[";
    for (size_t i = 0; i < outcome.next_actions.size(); ++i) {
        if (i) out += ",";
        out += detail::quoteJson(outcome.next_actions[i]);
    }
    out += "]";
    out += ",\"steps\":[";
    for (size_t i = 0; i < outcome.proof.steps.size(); ++i) {
        const auto& s = outcome.proof.steps[i];
        if (i) out += ",";
        out += "{\"title\":" + detail::quoteJson(s.title) +
               ",\"latex\":" + detail::quoteJson(s.latex) +
               ",\"note\":" + detail::quoteJson(s.note) +
               ",\"rule\":" + detail::quoteJson(s.rule) +
               ",\"rule_id\":" + detail::quoteJson(s.rule) + "}";
    }
    out += "]";
    out += ",\"kind\":" + detail::quoteJson(describeKind(req));
    out += "}";
    return out;
}

} // namespace calc_kernel
