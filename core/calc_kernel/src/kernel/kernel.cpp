// infinit — General Calculator pipeline orchestrator.
// SPDX-License-Identifier: Apache-2.0
#include "kernel/plugins.hpp"

#include "kernel/action_registry.hpp"
#include "kernel/internal.hpp"
#include "kernel/json.hpp"
#include "kernel/matrix_parser.hpp"

#include "calc_kernel/core/registry.hpp"

#include <algorithm>
#include <cstdlib>

namespace calc_kernel {
namespace {

using detail::Ex;
using detail::ParsedInput;

bool isExplicitMatrixAction(const std::string& action) {
    if (action == "matrix" || action == "det" || action == "inverse" ||
        action == "rank" || action == "transpose" || action == "multiply" ||
        action == "product_matrix" || action == "rref" ||
        action == "trace" || action == "eigenvalues")
        return true;
    return action == "hermitian_transpose" || action == "conj_transpose" ||
           action == "is_hermitian" || action == "is_unitary" ||
           action == "complex_qr" || action == "complex_cholesky" ||
           action == "hermitian_eigen" || action == "schur" ||
           action == "polar" || action == "qz" ||
           action == "generalized_eigen" || action == "jordan" ||
           action == "ldlt" || action == "sparse_preconditioned_solve" ||
           action == "lanczos" || action == "arnoldi" ||
           action == "randomized_svd" || action == "tikhonov" ||
           action == "tsvd" || action == "sylvester" ||
           action == "riccati" || action == "matrix_sqrt" ||
           action == "matrix_log";
}

bool isRawMatrixInput(const std::string& text, const std::string& variable) {
    const ParsedMatrix matrix = parseUnifiedMatrix(text);
    if (!matrix.ok) return false;
    for (const auto& row : matrix.rows) {
        for (const auto& cell : row) {
            const ParsedInput p = detail::parseInput(cell, variable);
            if (!p.ok || !p.expr || p.is_call || p.is_relation) return false;
        }
    }
    return true;
}

std::string normaliseAction(std::string action) {
    std::transform(action.begin(), action.end(), action.begin(),
                   [](unsigned char c) { return char(std::tolower(c)); });
    const auto spec = ActionRegistry::instance().lookup(action);
    return spec ? spec->canonical : std::string();
}

std::string resolveAction(const SolveRequest& req, const ParsedInput& p) {
    std::string requested = normaliseAction(req.requested_action);
    if (!requested.empty()) return requested;

    if (p.is_call) {
        // polar(r, theta) is the complex-number function; the matrix polar
        // decomposition takes a single matrix argument and keeps its action.
        if (p.call == "polar" && p.call_args.size() >= 2) return "simplify";
        if (const auto spec = ActionRegistry::instance().lookup(p.call))
            return spec->canonical;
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

    bool rawMatrixInput = false;
    if (input_ir) {
        req.input_ir = *input_ir;
        req.expression = irToExpression(input_ir);
        if (expression.empty()) expression = req.expression;
    } else if (!expression.empty()) {
        // Notebook definitions are exact rewrites, not guesses.  They are
        // expanded before human notation so `f(2)` sees the function body.
        SessionEnv env;
        if (const detail::Json* envJson = request.get("env")) {
            if (!detail::sessionEnvFromJson(*envJson, &env)) {
                return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
                       "\"diagnostic_code\":\"calc.bad_environment\",\"error\":"
                       "\"env must contain variables and functions\"}";
            }
        }
        if (!env.variables.empty() || !env.functions.empty())
            expression = expandSessionEnv(expression, env);

        const std::string explicitAction = normaliseAction(req.requested_action);
        const bool rawDeAction =
            explicitAction == "ode" || explicitAction == "pde" ||
            explicitAction == "ode_system";
        if (!rawDeAction && request.flag("human", true)) {
            const HumanParseResult human = parseHumanMath(expression);
            if (!human.ok) {
                return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
                       "\"diagnostic_code\":\"calc.bad_expression\",\"error\":" +
                       detail::quoteJson(human.error) + ",\"next_actions\":[]}";
            }
            expression = human.canonical_expr;
        }
        rawMatrixInput = !rawDeAction && !explicitAction.empty() &&
                         isExplicitMatrixAction(explicitAction) &&
                         isRawMatrixInput(expression, req.variable);
        if (!rawMatrixInput && !rawDeAction) {
            ParsedInput parsed = detail::parseInput(expression, req.variable);
            if (!parsed.ok) {
                return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
                       "\"diagnostic_code\":\"calc.bad_expression\",\"error\":" +
                       detail::quoteJson(parsed.error) + ",\"next_actions\":[]}";
            }
            IRPtr ir = detail::irFromExpr(parsed.expr);
            if (ir) req.input_ir = *ir;
        }
    } else {
        return "{\"ok\":false,\"closed_form\":false,\"numeric_only\":false,"
               "\"diagnostic_code\":\"calc.bad_request\",\"error\":\"missing expression\","
               "\"next_actions\":[]}";
    }
    req.expression = expression;

    ParsedInput parsed;
    if (!rawMatrixInput) parsed = detail::parseInput(expression, req.variable);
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
    } catch (const ode::OverflowError& e) {
        outcome.handled = true;
        outcome.closed_form = false;
        outcome.numeric_only = false;
        outcome.diagnostic_code = "integer_overflow";
        outcome.result_ir = req.input_ir;
        outcome.proof.steps.push_back({"Internal limit", "", e.what(), "integer_overflow"});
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
