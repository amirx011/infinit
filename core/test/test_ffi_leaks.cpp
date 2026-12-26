// FFI allocation/free leak contract exercised under LSan (detect_leaks=1).
// SPDX-License-Identifier: Apache-2.0
//
// Every C ABI boundary allocates results the caller must release:
//   ode_solve -> ode_free
//   calc_kernel_eval_json / parse_human_json / actions_json ->
//       calc_kernel_free_string
//   infinit_core_read_json / infinit_core_validate_json ->
//       infinit_free_result
//   infinit_cancel_token_create/retain/release/free
// This test walks success, refusal, invalid-input, cancellation and error
// paths repeatedly so the dedicated Nightly LSan step fails on a leak.
#include "infinit_assistant_core.h"
#include "odecore.h"
#include "calc_kernel/c_api.h"

#include <iostream>
#include <string>

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

int main() {
    static const char* odeRequests[] = {
        "{\"mode\":\"ode\",\"input\":\"y' + y/x = x^2\",\"lang\":\"en\"}",
        "{\"mode\":\"integral\",\"input\":\"x^2*sin(x)\",\"lang\":\"en\"}",
        "{\"mode\":\"ode\",\"input\":\"y' = sin(x*y)\",\"lang\":\"en\"}",
        "{\"mode\":\"ode\",\"input\":\"y' = sin(x*y), y(0) = 1\",\"lang\":\"en\"}",
        "{\"mode\":\"topic\",\"topic\":\"linalg_numeric_lu\","
        "\"matrix\":\"4, -2; -2, 4\",\"lang\":\"en\"}",
        "{}",
        "not json",
        "",
    };
    static const char* calcRequests[] = {
        "{\"expression\":\"x^2-5x+6=0\",\"action\":\"auto\",\"x\":\"x\"}",
        "{\"expression\":\"(x+1)^2\",\"action\":\"simplify\"}",
        "{}",
        "not json",
        "",
    };
    static const char* readRequests[] = {
        "{\"version\":1,\"backend\":\"ode\",\"input\":\"y' = y\"}",
        "{\"version\":1,\"backend\":\"calc\",\"expression\":\"1+1\"}",
        "{\"version\":1,\"backend\":\"ode\",\"mode\":\"parse\","
        "\"input\":\"(x+1)*(x+2)*(x+3)\",\"max_ast_nodes\":2}",
        "{\"version\":1,\"backend\":\"calc\",\"expression\":\"1+\"}",
        "{",
        "",
    };
    static const char* validateRequests[] = {
        "{\"version\":1,\"kind\":\"expression\",\"input\":\"x+x\","
        "\"candidate\":\"2*x\"}",
        "{\"version\":1,\"kind\":\"expression\",\"input\":\"x^2\","
        "\"candidate\":\"x^3\"}",
        "{\"version\":1,\"kind\":\"expression\",\"input\":\"sqrt(x-100)\","
        "\"candidate\":\"sqrt(x-101)\"}",
        "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\","
        "\"candidate\":\"y = 3*exp(x)\"}",
        "{\"version\":1,\"kind\":\"ode\",\"input\":\"y' = y\"}",
        "{\"version\":1,\"kind\":\"unknown\",\"input\":\"x\","
        "\"candidate\":\"x\"}",
        "not json",
        "",
    };

    // Warm up once, then repeat all allocation/free paths.
    for (int round = 0; round < 60; ++round) {
        for (const char* request : odeRequests) {
            char* raw = ode_solve(request);
            expect(raw != nullptr, "ode_solve always returns a heap result");
            ode_free(raw);
        }
        for (const char* request : calcRequests) {
            const char* raw = calc_kernel_eval_json(request);
            expect(raw != nullptr, "calc_kernel_eval_json returns a heap result");
            calc_kernel_free_string(raw);
            const char* parsed = calc_kernel_parse_human_json(request);
            expect(parsed != nullptr, "parse_human_json returns a heap result");
            calc_kernel_free_string(parsed);
        }
        {
            const char* actions = calc_kernel_actions_json();
            expect(actions != nullptr, "actions_json returns a heap result");
            calc_kernel_free_string(actions);
        }
        for (const char* request : readRequests) {
            char* raw = infinit_core_read_json(request, nullptr);
            expect(raw != nullptr, "read_json always returns a heap result");
            infinit_free_result(raw);
        }
        for (const char* request : validateRequests) {
            char* raw = infinit_core_validate_json(request, nullptr);
            expect(raw != nullptr, "validate_json always returns a heap result");
            infinit_free_result(raw);
        }
        {
            char* raw = infinit_core_read_json(nullptr, nullptr);
            expect(raw != nullptr, "null read request returns an error result");
            infinit_free_result(raw);
            raw = infinit_core_validate_json(nullptr, nullptr);
            expect(raw != nullptr, "null validate request returns an error result");
            infinit_free_result(raw);
        }
        {
            infinit_cancel_token_t* token = infinit_cancel_token_create();
            expect(token != nullptr, "cancel token allocated");
            if (token) {
                infinit_cancel_token_retain(token);
                infinit_cancel_token_cancel(token);
                char* raw = infinit_core_read_json(
                    "{\"version\":1,\"backend\":\"calc\",\"expression\":\"1+1\"}",
                    token);
                expect(raw != nullptr, "cancelled read returns a heap result");
                infinit_free_result(raw);
                raw = infinit_core_validate_json(
                    "{\"version\":1,\"kind\":\"expression\",\"input\":\"x\","
                    "\"candidate\":\"x\"}",
                    token);
                expect(raw != nullptr, "cancelled validate returns a heap result");
                infinit_free_result(raw);
                infinit_cancel_token_release(token);
                infinit_cancel_token_free(token);
            }
        }
    }
    infinit_free_result(nullptr);
    calc_kernel_free_string(nullptr);

    if (failures == 0) {
        std::cout << "All FFI leak-contract iterations passed.\n";
        return 0;
    }
    std::cout << failures << " FFI leak-contract failure(s)\n";
    return 1;
}
