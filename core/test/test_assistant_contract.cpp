// Exact-First refusal soundness and validator status contract.
// SPDX-License-Identifier: Apache-2.0
//
// Verifies the public C ABI contract documented in
// docs/verification/policy.md:
//   - unsupported ODEs refuse with ok=false, closed_form=false and a stable
//     diagnostic code (ode.f16 / ode.f19), never a silent numerical guess;
//   - an explicit IVP numeric fallback reports closed_form=false and
//     numeric_only=true;
//   - infinit_core_validate_json maps the five statuses in
//     infinit_assistant_core.h (VERIFIED, MISMATCH, UNVERIFIED, INVALID_INPUT,
//     CORE_ERROR) and their ok flag.
#include "infinit_assistant_core.h"
#include "odecore.h"
#include "calc_kernel/c_api.h"
#include "api/internal.hpp"

#include <iostream>
#include <limits>
#include <string>

using namespace api_detail;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static JVal parseJson(const std::string& text) {
    JsonParser parser(text);
    JVal v = parser.value();
    parser.ws();
    return v;
}

static JVal callOde(const std::string& request) {
    char* raw = ode_solve(request.c_str());
    if (!raw) return JVal();
    const std::string text(raw);
    ode_free(raw);
    return parseJson(text);
}

static JVal callValidate(const std::string& request,
                         infinit_cancel_token_t* token = nullptr) {
    char* raw = infinit_core_validate_json(request.c_str(), token);
    if (!raw) return JVal();
    const std::string text(raw);
    infinit_free_result(raw);
    return parseJson(text);
}

static std::string str(const JVal& obj, const char* key) {
    const JVal* v = obj.get(key);
    return v && v->kind == JVal::Str ? v->s : "";
}

static void expectRefusal(const std::string& request,
                          const std::string& code,
                          const std::string& label) {
    const JVal r = callOde(request);
    expect(!r.boolean("ok", true), label + ": ok is false");
    expect(!r.boolean("closed_form", true),
           label + ": refusal reports closed_form=false");
    expect(!r.boolean("numeric_only", true),
           label + ": refusal does not return a numeric guess");
    expect(str(r, "error_code") == code,
           label + ": stable error_code is " + code + " (got '" +
               str(r, "error_code") + "')");
}

static void expectValidate(const std::string& request, const std::string& status,
                           bool ok, infinit_cancel_token_t* token,
                           const std::string& label) {
    const JVal r = callValidate(request, token);
    expect(str(r, "status") == status,
           label + ": status is " + status + " (got '" + str(r, "status") + "')");
    expect(r.boolean("ok", !ok) == ok, label + ": ok flag matches status");
}

int main() {
    // ------------------------------------------------ Exact-First refusals
    expectRefusal("{\"mode\":\"ode\",\"input\":\"y' = sin(x*y)\",\"lang\":\"en\"}",
                  "ode.f16", "generic unsupported shape");
    expectRefusal("{\"mode\":\"ode\",\"input\":\"y' = exp(x*y)\",\"lang\":\"en\"}",
                  "ode.f16", "exponential product shape");
    expectRefusal("{\"mode\":\"ode\",\"input\":\"y' = x^2 + y^2\",\"lang\":\"en\"}",
                  "ode.f19", "plain Riccati shape");
    expectRefusal("{\"mode\":\"ode\",\"input\":\"y'' + y*y' = x\",\"lang\":\"en\"}",
                  "ode.f14", "nonlinear second-order shape");

    {
        const JVal r = callOde(
            "{\"mode\":\"ode\",\"input\":\"y' = y\",\"lang\":\"en\"}");
        expect(r.boolean("ok"), "supported ODE still solves");
        expect(r.boolean("closed_form"), "supported ODE reports closed_form=true");
        expect(r.boolean("verified"), "supported ODE is verified");
        expect(str(r, "error_code").empty(), "supported ODE has no error_code");
    }

    {
        // The numeric RK4 fallback is only for an explicit IVP request and
        // must declare itself numeric-only and not closed-form.
        const JVal r = callOde(
            "{\"mode\":\"ode\",\"input\":\"y' = sin(x*y), y(0) = 1\","
            "\"lang\":\"en\"}");
        expect(r.boolean("ok"), "numeric IVP fallback succeeds");
        expect(!r.boolean("closed_form", true),
               "numeric IVP fallback reports closed_form=false");
        expect(r.boolean("numeric_only"), "numeric IVP fallback reports numeric_only");
        expect(str(r, "error_code").empty(),
               "successful numeric IVP has no error_code");
    }

    {
        // Calc kernel errors use the same closed_form=false contract.
        const char* raw = calc_kernel_eval_json("");
        expect(raw != nullptr, "empty calc request returns an error string");
        if (raw) {
            const JVal r = parseJson(raw);
            expect(!r.boolean("ok", true), "empty calc request fails");
            expect(!r.boolean("closed_form", true),
                   "calc error reports closed_form=false");
            calc_kernel_free_string(raw);
        }
    }

    // -------------------------------------------- validator status mapping
    expectValidate(
        "{\"version\":1,\"kind\":\"expression\",\"input\":\"x+x\","
        "\"candidate\":\"2*x\"}",
        "VERIFIED", true, nullptr, "equivalent expression");
    expectValidate(
        "{\"version\":1,\"kind\":\"expression\",\"input\":\"x^2\","
        "\"candidate\":\"x^3\"}",
        "MISMATCH", false, nullptr, "wrong expression");
    expectValidate(
        "{\"version\":1,\"kind\":\"expression\",\"input\":\"sqrt(x-100)\","
        "\"candidate\":\"sqrt(x-101)\"}",
        "UNVERIFIED", false, nullptr, "no finite samples");
    expectValidate(
        "{\"version\":1,\"kind\":\"expression\",\"input\":\"x+x\"}",
        "INVALID_INPUT", false, nullptr, "missing candidate");
    expectValidate(
        "{\"version\":1,\"kind\":\"unknown\",\"input\":\"x\","
        "\"candidate\":\"x\"}",
        "INVALID_INPUT", false, nullptr, "unknown kind");

    {
        // Large-magnitude equivalent expressions must use relative tolerance
        // rather than a pure absolute threshold.
        expectValidate(
            "{\"version\":1,\"kind\":\"expression\",\"input\":\"exp(10*x)\","
            "\"candidate\":\"sinh(10*x)+cosh(10*x)\"}",
            "VERIFIED", true, nullptr,
            "large-magnitude equivalent expression");
    }

    {
        bool rejected = false;
        try {
            (void)parseJson("{\"x\":1e9999}");
        } catch (...) {
            rejected = true;
        }
        expect(rejected, "non-finite JSON number input is rejected");

        JVal inf;
        inf.kind = JVal::Num;
        inf.n = std::numeric_limits<double>::infinity();
        expect(jvalToJson(inf) == "null",
               "non-finite JSON number serialises as null");
        JVal nan;
        nan.kind = JVal::Num;
        nan.n = std::numeric_limits<double>::quiet_NaN();
        expect(jvalToJson(nan) == "null", "NaN JSON number serialises as null");
    }

    {
        infinit_cancel_token_t* token = infinit_cancel_token_create();
        expect(token != nullptr, "cancel token allocated");
        if (token) {
            infinit_cancel_token_cancel(token);
            const JVal r = callValidate(
                "{\"version\":1,\"kind\":\"expression\",\"input\":\"x\","
                "\"candidate\":\"x\"}",
                token);
            expect(str(r, "status") == "CORE_ERROR",
                   "cancelled validation reports CORE_ERROR");
            char* rawRead = infinit_core_read_json(
                "{\"version\":1,\"backend\":\"calc\",\"expression\":\"1+1\"}",
                token);
            const JVal cancelled =
                rawRead ? parseJson(std::string(rawRead)) : JVal();
            if (rawRead) infinit_free_result(rawRead);
            expect(str(cancelled, "status") == "CANCELLED",
                   "cancelled read reports CANCELLED");
            const JVal* numerical = cancelled.get("numerical");
            const JVal* values = numerical ? numerical->get("values") : nullptr;
            expect(values && values->kind == JVal::Arr,
                   "cancelled read numerical.values is an array");
            infinit_cancel_token_free(token);
        }
    }

    {
        // Forwarded ODE/topic requests must preserve topic-specific fields such
        // as "kind"; otherwise callers silently get the default sub-case.
        const std::string topic =
            "\"mode\":\"topic\",\"topic\":\"geom_transform_3d\","
            "\"kind\":\"so3\","
            "\"q\":\"0.95831484749990992,0.25555062599997597,0,0.12777531299998798\","
            "\"v\":\"-2, -2, 1\"";
        const JVal direct = callOde("{" + topic + "}");
        char* rawRead = infinit_core_read_json(
            ("{\"version\":1,\"backend\":\"ode\"," + topic + "}").c_str(),
            nullptr);
        const JVal wrapper =
            rawRead ? parseJson(std::string(rawRead)) : JVal();
        if (rawRead) infinit_free_result(rawRead);
        const JVal* raw = wrapper.get("raw_result");
        const JVal* sol = raw ? raw->get("solution") : nullptr;
        const JVal* dsol = direct.get("solution");
        expect(raw && raw->boolean("ok"), "forwarded geom topic succeeds");
        expect(sol && dsol && str(*sol, "plain") == str(*dsol, "plain") &&
                   str(*sol, "plain").find("R = [[") != std::string::npos,
               "forwarded geom topic preserves kind=so3");
    }

    if (failures == 0) {
        std::cout << "All assistant contract tests passed.\n";
        return 0;
    }
    std::cout << failures << " contract failure(s)\n";
    return 1;
}
