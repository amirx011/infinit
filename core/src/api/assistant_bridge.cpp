// infinit — assistant core bridge: core reading across ode and calc backends.
// SPDX-License-Identifier: Apache-2.0

#include "api/assistant_internal.hpp"

#include "foundation/expression/expr.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"
#include "odecore.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

using namespace api_detail;

namespace assistant_detail {

std::string readJson(const std::string& requestJson,
                     const infinit_cancel_token_t* token) {
    throwIfCancelled(token);
    if (requestJson.empty())
        return readErrorJson("INVALID_INPUT", "bad_request", "empty request");

    JVal req;
    try {
        JsonParser parser(requestJson);
        req = parser.value();
        parser.ws();
        if (parser.i != requestJson.size())
            return readErrorJson("INVALID_INPUT", "bad_request",
                                 "trailing characters after JSON request");
    } catch (const std::exception& e) {
        return readErrorJson("INVALID_INPUT", "bad_request", e.what());
    }
    if (req.kind != JVal::Obj)
        return readErrorJson("INVALID_INPUT", "bad_request",
                             "request must be a JSON object");

    std::string backend = lowerCopy(req.str("backend", req.str("engine", "auto")));
    const JVal* odeRequest = req.get("ode_request");
    const JVal* calcRequest = req.get("calc_request");
    if (backend.empty() || backend == "auto") {
        if ((calcRequest && calcRequest->kind == JVal::Obj) ||
            req.get("action") || req.get("expression")) {
            backend = "calc";
        } else {
            backend = "ode";
        }
    } else if (backend == "calc" || backend == "calc_kernel" ||
               backend == "calculator") {
        backend = "calc";
    } else if (backend == "ode" || backend == "ode_solve" ||
               backend == "core") {
        backend = "ode";
    } else {
        return readErrorJson("INVALID_INPUT", "bad_backend",
                             "unknown backend: " + backend);
    }

    std::string rawText;
    std::string input;
    std::string variable = req.str("x", req.str("variable", "x"));
    if (variable.empty()) variable = "x";

    if (backend == "ode") {
        std::string body;
        if (odeRequest && odeRequest->kind == JVal::Obj) {
            body = jvalToJson(*odeRequest);
            input = odeRequest->str("input", odeRequest->str("equation", ""));
            variable = odeRequest->str("x", variable);
        } else {
            JVal forwarded;
            forwarded.kind = JVal::Obj;
            for (const auto& kv : req.obj) {
                const std::string& key = kv.first;
                if (key == "version" || key == "backend" || key == "engine" ||
                    key == "ode_request" || key == "calc_request" ||
                    key == "max_ast_depth" || key == "max_ast_nodes" ||
                    key == "candidate" || key == "expected" || key == "kind") {
                    continue;
                }
                forwarded.obj[key] = kv.second;
            }
            if (!forwarded.get("mode")) {
                JVal mode;
                mode.kind = JVal::Str;
                mode.s = "ode";
                forwarded.obj["mode"] = mode;
            }
            if (!forwarded.get("input")) {
                std::string fallback = forwarded.str("equation",
                                                    forwarded.str("expression", ""));
                if (!fallback.empty()) {
                    JVal in;
                    in.kind = JVal::Str;
                    in.s = fallback;
                    forwarded.obj["input"] = in;
                }
            }
            body = jvalToJson(forwarded);
            input = forwarded.str("input", "");
            variable = forwarded.str("x", variable);
        }
        throwIfCancelled(token);
        char* raw = ode_solve(body.c_str());
        if (!raw) throw std::runtime_error("ode_solve returned no response");
        rawText.assign(raw);
        ode_free(raw);
    } else {
        std::string body;
        if (calcRequest && calcRequest->kind == JVal::Obj) {
            body = jvalToJson(*calcRequest);
            input = calcRequest->str("expression",
                                     calcRequest->str("input", ""));
            variable = calcRequest->str("x",
                                        calcRequest->str("variable", variable));
        } else {
            JVal forwarded;
            forwarded.kind = JVal::Obj;
            auto putStr = [&](const char* key, const std::string& value) {
                JVal v;
                v.kind = JVal::Str;
                v.s = value;
                forwarded.obj[key] = v;
            };
            input = req.str("expression", req.str("input", ""));
            putStr("expression", input);
            putStr("action", req.str("action", "auto"));
            putStr("mode", req.str("mode", "strict_exact"));
            putStr("x", variable);
            if (const JVal* env = req.get("env")) forwarded.obj["env"] = *env;
            if (const JVal* ir = req.get("ir")) forwarded.obj["ir"] = *ir;
            if (const JVal* human = req.get("human")) {
                forwarded.obj["human"] = *human;
            }
            body = jvalToJson(forwarded);
        }
        throwIfCancelled(token);
        const char* raw = calc_kernel_eval_json(body.c_str());
        if (!raw) {
            throw std::runtime_error("calc_kernel_eval_json returned no response");
        }
        rawText.assign(raw);
        calc_kernel_free_string(raw);
    }

    throwIfCancelled(token);
    JVal raw;
    try {
        JsonParser parser(rawText);
        raw = parser.value();
        parser.ws();
        if (parser.i != rawText.size() || raw.kind != JVal::Obj)
            throw std::runtime_error("backend returned malformed JSON");
    } catch (const std::exception& e) {
        return readErrorJson("CORE_ERROR", "core_error", e.what());
    }

    const bool rawOk = raw.boolean("ok", false);
    std::string errorCode = backend == "ode" ? rawString(raw, "error_code")
                                             : rawString(raw, "diagnostic_code");
    std::string errorMessage = rawString(raw, "error");
    if (!rawOk && errorMessage.empty()) errorMessage = rawString(raw, "error_detail");
    if (!rawOk && errorCode.empty()) errorCode = "core_error";

    std::string status = "OK";
    if (!rawOk) {
        const bool invalidInput =
            errorCode == "bad_request" || errorCode == "bad_expression" ||
            errorCode == "bad_characters" || errorCode == "too_long" ||
            errorCode == "calc.bad_request" || errorCode == "calc.bad_expression" ||
            errorCode == "calc.bad_ir" || errorCode == "calc.bad_environment" ||
            errorCode == "calc.bad_parse" || errorCode == "unknown_function";
        status = invalidInput ? "INVALID_INPUT" : "CORE_ERROR";
    }

    const AstLimits limits = readAstLimits(req);
    std::vector<std::string> astCandidates;
    if (backend == "ode") {
        appendUnique(astCandidates, nestedString(raw, "normalized", "plain"));
        appendUnique(astCandidates, nestedString(raw, "solution", "plain"));
        appendUnique(astCandidates, nestedString(raw, "explicit_y", "plain"));
        appendUnique(astCandidates, rawString(raw, "interpreted_as"));
        appendUnique(astCandidates, rawString(raw, "expr"));
        appendUnique(astCandidates, trim(input));
    } else {
        appendUnique(astCandidates, rawString(raw, "result_expr"));
        if (const JVal* sols = raw.get("finite_solutions")) {
            if (sols->kind == JVal::Arr)
                for (const auto& s : sols->arr)
                    if (s.kind == JVal::Str) appendUnique(astCandidates, s.s);
        }
        appendUnique(astCandidates, rawString(raw, "solution_set"));
        appendUnique(astCandidates, trim(input));
    }

    ode::Ex parsedExpr;
    std::string parsedExpression;
    for (const auto& candidate : astCandidates) {
        std::string trimmed = trim(candidate);
        if (trimmed.empty()) continue;
        try {
            parsedExpr = ode::parseODEExpr(trimmed, variable);
            if (parsedExpr) {
                parsedExpression = trimmed;
                break;
            }
        } catch (...) {
            // Try the next representation; a solution set is not an Expr.
        }
    }
    throwIfCancelled(token);
    const AstResult ast = astJson(parsedExpr, limits, token);

    const std::string odeNormalized = nestedString(raw, "normalized", "plain");
    const std::string odeSolution = nestedString(raw, "solution", "plain");
    const std::string odeExplicit = nestedString(raw, "explicit_y", "plain");
    const std::string calcResult = rawString(raw, "result_expr");
    const std::string calcSet = rawString(raw, "solution_set");

    std::string canonical;
    std::string simplified;
    if (backend == "ode") {
        // The explicit family is the primary answer; the implicit solution is
        // the kernel's simplified/derived form.
        canonical = !odeExplicit.empty() ? odeExplicit
                    : (!odeSolution.empty() ? odeSolution : odeNormalized);
        simplified = !odeSolution.empty() ? odeSolution
                     : (!odeExplicit.empty() ? odeExplicit : odeNormalized);
    } else {
        canonical = !calcSet.empty() ? calcSet : calcResult;
        simplified = !calcResult.empty() ? calcResult : calcSet;
    }

    std::vector<std::string> equivalentForms;
    if (backend == "ode") {
        collectPlainForms(raw, "also_forms", equivalentForms);
        collectPlainForms(raw, "roots", equivalentForms);
        collectPlainForms(raw, "family_branches", equivalentForms);
        collectPlainForms(raw, "envelope", equivalentForms);
        appendUnique(equivalentForms, odeSolution);
        appendUnique(equivalentForms, odeExplicit);
        appendUnique(equivalentForms, odeNormalized);
    } else {
        if (const JVal* sols = raw.get("finite_solutions")) {
            if (sols->kind == JVal::Arr)
                for (const auto& s : sols->arr)
                    if (s.kind == JVal::Str) appendUnique(equivalentForms, s.s);
        }
        appendUnique(equivalentForms, calcResult);
    }

    const bool verified = rawOk && raw.boolean("verified", false);
    const std::string stepsJson = jsonArrayOrEmpty(raw, "steps");
    const std::string checksJson = jsonArrayOrEmpty(raw, "checks");
    const std::string assumptionsJson = jsonArrayOrEmpty(raw, "assumptions");
    const std::string warningsJson = jsonArrayOrEmpty(raw, "warnings");

    std::string hierarchyCategory;
    if (backend == "ode") {
        hierarchyCategory = rawString(raw, "type_id");
    } else {
        hierarchyCategory = rawString(raw, "kind");
        if (hierarchyCategory.empty()) hierarchyCategory = rawString(raw, "action");
    }
    const std::string typeId = backend == "ode" ? rawString(raw, "type_id")
                                                : hierarchyCategory;
    const std::string method = backend == "ode"
                                   ? rawString(raw, "method")
                                   : rawString(raw, "action");

    std::string diagnostics = "[]";
    if (!rawOk) {
        diagnostics = "[{\"code\":" + q(errorCode) + ",\"message\":" +
                      q(errorMessage) + "}]";
    }

    auto numericOf = [&](const ode::Ex& e, double* out) -> bool {
        if (!e) return false;
        std::vector<std::string> syms;
        ode::collectSymbols(e, syms);
        if (!syms.empty()) return false;
        ode::PreparedReal prep(e);
        if (!prep.ok()) return false;
        bool finite = false;
        const double v = prep.eval(&finite);
        if (!finite) return false;
        *out = v;
        return true;
    };

    bool hasNumeric = raw.boolean("has_numeric", false);
    std::string numericJson = "null";
    if (hasNumeric) {
        numericJson = rawFieldJson(raw, "numeric_value", "null");
    } else {
        double value = 0.0;
        if (numericOf(parsedExpr, &value)) {
            hasNumeric = true;
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%.17g", value);
            numericJson = buf;
        }
    }
    std::vector<double> numericValues;
    if (const JVal* sols = raw.get("finite_solutions")) {
        if (sols->kind == JVal::Arr) {
            for (const auto& s : sols->arr) {
                if (s.kind != JVal::Str) continue;
                try {
                    ode::Ex e = ode::parseODEExpr(s.s, variable);
                    double v = 0.0;
                    if (numericOf(e, &v)) numericValues.push_back(v);
                } catch (...) {
                }
            }
        }
    }
    std::string valuesJson = "[";
    for (std::size_t i = 0; i < numericValues.size(); ++i) {
        if (i) valuesJson += ",";
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.17g", numericValues[i]);
        valuesJson += buf;
    }
    valuesJson += "]";

    std::string numerical = "{";
    numerical += "\"has_numeric\":";
    numerical += hasNumeric ? "true" : "false";
    numerical += ",\"value\":";
    numerical += numericJson;
    numerical += ",\"values\":";
    numerical += valuesJson;
    numerical += ",\"numeric_only\":";
    numerical += raw.boolean("numeric_only", false) ? "true" : "false";
    numerical += "}";

    std::string out = "{";
    out += "\"version\":1,\"ok\":" + std::string(rawOk ? "true" : "false");
    out += ",\"status\":" + q(status);
    out += ",\"backend\":" + q(backend);
    out += ",\"input\":" + q(input);
    out += ",\"parsed_expression\":" + q(parsedExpression);
    out += ",\"ast\":" + ast.json;
    out += ",\"ast_truncated\":" + std::string(ast.truncated ? "true" : "false");
    out += ",\"category\":" + q(hierarchyCategory);
    out += ",\"type_id\":" + q(typeId);
    out += ",\"method\":" + q(method);
    out += ",\"steps\":" + stepsJson;
    out += ",\"raw_result\":" + jvalToJson(raw);
    out += ",\"canonical_result\":" + jsonStringOrNull(canonical);
    out += ",\"simplified_result\":" + jsonStringOrNull(simplified);
    out += ",\"equivalent_forms\":" + formsJson(equivalentForms);
    out += ",\"numerical\":" + numerical;
    out += ",\"domain\":{\"assumptions\":" + assumptionsJson +
           ",\"warnings\":" + warningsJson + "}";
    out += ",\"assumptions\":" + assumptionsJson;
    out += ",\"warnings\":" + warningsJson;
    out += ",\"checks\":" + checksJson;
    out += ",\"verified\":" + std::string(verified ? "true" : "false");
    out += ",\"error_code\":" + q(rawOk ? "" : errorCode);
    out += ",\"error\":" + q(rawOk ? "" : errorMessage);
    out += ",\"diagnostics\":" + diagnostics;
    out += "}";
    return out;
}

} // namespace assistant_detail
