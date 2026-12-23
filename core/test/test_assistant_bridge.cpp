// Tests for the Infinit Assistant core bridge C ABI.
// SPDX-License-Identifier: Apache-2.0

#include "infinit_assistant_core.h"
#include "api/internal.hpp"

#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace api_detail;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static std::string callRead(const std::string& request,
                            infinit_cancel_token_t* token = nullptr) {
    char* raw = infinit_core_read_json(request.c_str(), token);
    if (!raw) return "";
    std::string out(raw);
    infinit_free_result(raw);
    return out;
}

static std::string callValidate(const std::string& request,
                                infinit_cancel_token_t* token = nullptr) {
    char* raw = infinit_core_validate_json(request.c_str(), token);
    if (!raw) return "";
    std::string out(raw);
    infinit_free_result(raw);
    return out;
}

static JVal parseJson(const std::string& text) {
    JsonParser parser(text);
    JVal v = parser.value();
    parser.ws();
    return v;
}

static std::string str(const JVal& obj, const char* key) {
    const JVal* v = obj.get(key);
    return v && v->kind == JVal::Str ? v->s : "";
}

int main() {
    expect(std::string(infinit_core_bridge_version()) == "1.0.0",
           "bridge version is reported");

    {
        const std::string body = callRead(
            "{\"version\":1,\"backend\":\"ode\",\"input\":\"y' = y\"}");
        const JVal r = parseJson(body);
        expect(r.boolean("ok"), "ODE read succeeds");
        expect(str(r, "backend") == "ode", "ODE backend is selected");
        expect(str(r, "status") == "OK", "ODE read status is OK");
        expect(r.boolean("verified"), "ODE solve is verified by the core");
        const JVal* ast = r.get("ast");
        expect(ast && ast->kind == JVal::Obj, "ODE read exposes an AST");
        if (ast) {
            expect(!ast->boolean("truncated", true), "AST is not truncated");
            expect(ast->get("root") && ast->get("root")->kind == JVal::Obj,
                   "AST has a root node");
        }
        const JVal* steps = r.get("steps");
        expect(steps && steps->kind == JVal::Arr && !steps->arr.empty(),
               "ODE read preserves the core steps");
        expect(r.get("raw_result") && r.get("raw_result")->kind == JVal::Obj,
               "ODE read wraps raw_result");
        expect(str(r, "parsed_expression") == "y",
               "ODE read reports the parsed core expression");
    }

    {
        const std::string body = callRead(
            "{\"version\":1,\"backend\":\"calc\",\"expression\":\"x^2-5x+6=0\","
            "\"action\":\"auto\"}");
        const JVal r = parseJson(body);
        expect(r.boolean("ok"), "calc read succeeds");
        expect(str(r, "backend") == "calc", "calc backend is selected");
        expect(str(r, "status") == "OK", "calc read status is OK");
        const JVal* raw = r.get("raw_result");
        expect(raw && raw->kind == JVal::Obj && raw->boolean("ok"),
               "calc read wraps the kernel result");
        const JVal* ast = r.get("ast");
        expect(ast && ast->kind == JVal::Obj && ast->get("root"),
               "calc read exposes an AST");
    }

    {
        const std::string body = callRead(
            "{\"version\":1,\"backend\":\"ode\",\"mode\":\"parse\","
            "\"input\":\"(x+1)*(x+2)*(x+3)\",\"max_ast_nodes\":2}");
        const JVal r = parseJson(body);
        const JVal* ast = r.get("ast");
        expect(ast && ast->boolean("truncated"), "AST node limit truncates");
        if (ast) {
            const JVal* count = ast->get("node_count");
            expect(count && count->kind == JVal::Num && count->n <= 2,
                   "AST node_count respects max_ast_nodes");
        }
    }

    {
        const std::string body = callRead(
            "{\"version\":1,\"backend\":\"ode\",\"mode\":\"parse\","
            "\"input\":\"(x+1)*(x+2)*(x+3)\",\"max_ast_depth\":1}");
        const JVal r = parseJson(body);
        const JVal* ast = r.get("ast");
        expect(ast && ast->boolean("truncated"), "AST depth limit truncates");
    }

    {
        const JVal r = parseJson(callRead("{"));
        expect(!r.boolean("ok"), "malformed read fails");
        expect(str(r, "status") == "INVALID_INPUT",
               "malformed read is INVALID_INPUT");
        expect(str(r, "error_code") == "bad_request",
               "malformed read reports bad_request");
        expect(r.get("ast") && r.get("ast")->kind == JVal::Null,
               "malformed read still carries the full envelope");
    }

    {
        const JVal r = parseJson(callRead(
            "{\"version\":1,\"backend\":\"calc\",\"expression\":\"1+1\"}",
            nullptr));
        expect(r.boolean("ok"), "read with a null cancel token works");
    }

    {
        const JVal r = parseJson(callRead(
            "{\"version\":1,\"backend\":\"calc\",\"expression\":\"1+\"}", nullptr));
        expect(!r.boolean("ok"), "invalid expression fails");
        expect(str(r, "status") == "INVALID_INPUT",
               "invalid expression is INVALID_INPUT");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"x+x\","
            "\"candidate\":\"2*x\"}"));
        expect(str(r, "status") == "VERIFIED", "equivalent expression verifies");
        expect(r.boolean("ok"), "VERIFIED validation has ok=true");
        expect(r.get("levels") && r.get("levels")->kind == JVal::Obj,
               "validation exposes levels");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"x^2\","
            "\"candidate\":\"x^3\"}"));
        expect(str(r, "status") == "MISMATCH", "wrong expression is MISMATCH");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"x+x\"}"));
        expect(str(r, "status") == "INVALID_INPUT",
               "missing candidate is INVALID_INPUT");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\","
            "\"input\":\"sin(x)^2 + cos(x)^2\",\"candidate\":\"1\"}"));
        expect(str(r, "status") == "VERIFIED",
               "equivalent trig identity verifies via core evidence");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\","
            "\"candidate\":\"y = 3*exp(x)\"}"));
        expect(str(r, "status") == "VERIFIED", "ODE solution verifies");
        const JVal* levels = r.get("levels");
        const JVal* ode = levels ? levels->get("ode") : nullptr;
        expect(ode && ode->boolean("ok"), "ODE level is ok");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\","
            "\"candidate\":\"y = x\"}"));
        expect(str(r, "status") == "MISMATCH", "wrong ODE solution is MISMATCH");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\"}"));
        expect(str(r, "status") == "INVALID_INPUT",
               "missing ODE candidate is INVALID_INPUT");
    }

    {
        const JVal r = parseJson(callRead(
            "{\"version\":1,\"backend\":\"calc\","
            "\"expression\":\"x^2-5x+6=0\",\"action\":\"auto\"}"));
        expect(r.boolean("ok"), "calc solve read succeeds");
        const JVal* raw = r.get("raw_result");
        const JVal* fs = raw ? raw->get("finite_solutions") : nullptr;
        expect(fs && fs->kind == JVal::Arr && fs->arr.size() == 2,
               "calc solve read preserves finite_solutions");
        const JVal* num = r.get("numerical");
        const JVal* values = num ? num->get("values") : nullptr;
        expect(values && values->kind == JVal::Arr &&
                   values->arr.size() == 2,
               "calc solve read exposes numerical values");
        expect(str(r, "canonical_result") == "\\{2,\\ 3\\}",
               "calc solve read exposes the raw set canonical form");
    }

    {
        const JVal r = parseJson(callRead(
            "{\"version\":1,\"backend\":\"ode\",\"input\":\"y' = y\"}"));
        expect(r.boolean("ok"), "ODE read succeeds for form separation");
        expect(str(r, "canonical_result").find("exp(x)") != std::string::npos,
               "ODE canonical form is the explicit family");
        expect(str(r, "simplified_result").find("ln") != std::string::npos,
               "ODE simplified form is the implicit solution");
    }

    {
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\","
            "\"input\":\"(x+1)^2\",\"candidate\":\"x^2+2*x+1\"}"));
        expect(str(r, "status") == "VERIFIED",
               "algebraically equivalent expansion verifies");
    }

    {
        const JVal sign = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\","
            "\"input\":\"x+1\",\"candidate\":\"x-1\"}"));
        expect(str(sign, "status") == "MISMATCH",
               "sign error is rejected as MISMATCH");
        const JVal constant = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\","
            "\"input\":\"2*(x+1)\",\"candidate\":\"2*x+1\"}"));
        expect(str(constant, "status") == "MISMATCH",
               "constant error is rejected as MISMATCH");
    }

    {
        const JVal badDomain = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\","
            "\"input\":\"ln(x^2)\",\"candidate\":\"2*ln(x)\","
            "\"domain\":[-2,2]}"));
        expect(str(badDomain, "status") == "MISMATCH",
               "domain violation in sampling is MISMATCH");
        const JVal goodDomain = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\","
            "\"input\":\"ln(x^2)\",\"candidate\":\"2*ln(abs(x))\","
            "\"domain\":[-2,-1]}"));
        expect(str(goodDomain, "status") == "VERIFIED",
               "equivalent expression on a valid domain verifies");
    }

    {
        const JVal badDomain = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"x\","
            "\"candidate\":\"x\",\"domain\":[2,1]}"));
        expect(str(badDomain, "status") == "INVALID_INPUT",
               "inverted domain bounds are INVALID_INPUT");
        expect(str(badDomain, "error_code") == "invalid_domain",
               "inverted domain reports invalid_domain");
        const JVal badCandidate = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"x\","
            "\"candidate\":\"(\"}"));
        expect(str(badCandidate, "status") == "INVALID_INPUT",
               "unparseable candidate is INVALID_INPUT");
        const JVal coreError = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"x\","
            "\"candidate\":\"x\",\"expected\":\"1+\"}"));
        expect(str(coreError, "status") == "CORE_ERROR",
               "invalid expected value is CORE_ERROR");
    }

    {
        const JVal withInitial = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\","
            "\"candidate\":\"C*exp(x)\","
            "\"initial_conditions\":{\"x\":0,\"y\":3}}"));
        expect(str(withInitial, "status") == "VERIFIED",
               "initial condition fixes the arbitrary constant");
        const JVal wrongInitial = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\","
            "\"candidate\":\"3*exp(x)\","
            "\"initial_conditions\":{\"x\":0,\"y\":5}}"));
        expect(str(wrongInitial, "status") == "MISMATCH",
               "inconsistent initial condition is MISMATCH");
        const JVal boundary = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\","
            "\"input\":\"y'' + y = 0\",\"candidate\":\"y = sin(x)\","
            "\"initial_conditions\":{\"x\":0,\"y\":0},"
            "\"boundary_conditions\":{\"x\":\"pi/2\",\"y\":1}}"));
        expect(str(boundary, "status") == "VERIFIED",
               "boundary condition verifies");
        const JVal wrongBoundary = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\","
            "\"candidate\":\"3*exp(x)\","
            "\"boundary_conditions\":[{\"x\":0,\"y\":3},"
            "{\"x\":1,\"y\":3}]}"));
        expect(str(wrongBoundary, "status") == "MISMATCH",
               "inconsistent boundary conditions are MISMATCH");
    }

    {
        for (const char* candidate : {"y = C_1*exp(x)", "y = -C*exp(x)",
                                      "y = 2*C*exp(x)"}) {
            const std::string req =
                std::string("{\"version\":1,\"kind\":\"ode\","
                            "\"input\":\"y' = y\",\"candidate\":\"") +
                candidate +
                "\",\"expected\":\"y = C*exp(x)\"}";
            const JVal r = parseJson(callValidate(req));
            expect(str(r, "status") == "VERIFIED",
                   std::string("constant equivalence accepts ") + candidate);
        }
        const JVal wrongConstants = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\","
            "\"candidate\":\"C*exp(x)\","
            "\"expected\":\"C*x*exp(x)\"}"));
        expect(str(wrongConstants, "status") == "MISMATCH",
               "non-constant relative factor is MISMATCH");
    }

    {
        const JVal singularDomain = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = 1/x\","
            "\"candidate\":\"ln(abs(x)) + C\",\"domain\":[0,2]}"));
        expect(str(singularDomain, "status") == "MISMATCH",
               "ODE domain restriction catches a singular point");
        const JVal safeDomain = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = 1/x\","
            "\"candidate\":\"ln(abs(x)) + C\",\"domain\":[1,2]}"));
        expect(str(safeDomain, "status") == "VERIFIED",
               "ODE domain restriction passes on a safe interval");
    }

    {
        infinit_cancel_token_t* token = infinit_cancel_token_create();
        expect(token != nullptr, "cancel token can be created");
        if (token) {
            infinit_cancel_token_retain(token);
            infinit_cancel_token_release(token);
            infinit_cancel_token_cancel(token);
            expect(infinit_cancel_token_is_cancelled(token) == 1,
                   "cancelled token reports cancelled");

            const JVal read = parseJson(callRead(
                "{\"version\":1,\"backend\":\"calc\",\"expression\":\"1+1\"}",
                token));
            expect(!read.boolean("ok"), "cancelled read fails");
            expect(str(read, "status") == "CANCELLED",
                   "cancelled read reports CANCELLED");
            expect(str(read, "error_code") == "cancelled",
                   "cancelled read reports cancelled error code");

            const JVal validate = parseJson(callValidate(
                "{\"version\":1,\"kind\":\"expression\",\"input\":\"x\","
                "\"candidate\":\"x\"}",
                token));
            expect(str(validate, "status") == "CORE_ERROR",
                   "cancelled validation reports CORE_ERROR");
            expect(str(validate, "error_code") == "cancelled",
                   "cancelled validation reports cancelled error code");

            infinit_cancel_token_free(token);
        }
    }

    {
        infinit_cancel_token_t* token = infinit_cancel_token_create();
        expect(token != nullptr, "cancel token created for refcount stress");
        if (token) {
            std::vector<std::thread> threads;
            for (int i = 0; i < 8; ++i) {
                threads.emplace_back([token, i]() {
                    for (int j = 0; j < 200; ++j) {
                        infinit_cancel_token_retain(token);
                        if (i == 0 && j == 100) {
                            infinit_cancel_token_cancel(token);
                        }
                        (void)infinit_cancel_token_is_cancelled(token);
                        infinit_cancel_token_release(token);
                    }
                });
            }
            for (auto& thread : threads) thread.join();
            expect(infinit_cancel_token_is_cancelled(token) == 1,
                   "stress cancellation reaches the token");
            infinit_cancel_token_free(token);
        }
    }

    {
        infinit_cancel_token_t* nullToken = nullptr;
        infinit_cancel_token_retain(nullToken);
        infinit_cancel_token_release(nullToken);
        infinit_cancel_token_cancel(nullToken);
        infinit_cancel_token_free(nullToken);
        expect(infinit_cancel_token_is_cancelled(nullToken) == 0,
               "null cancel token is safe and not cancelled");
        const JVal r = parseJson(callValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"x\","
            "\"candidate\":\"x\"}",
            nullToken));
        expect(str(r, "status") == "VERIFIED",
               "null cancel token works for validation");
        infinit_free_result(nullptr);
    }

    if (failures == 0) {
        std::cout << "OK\n";
        return 0;
    }
    std::cout << failures << " failure(s)\n";
    return 1;
}
