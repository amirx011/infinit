// infinit — unit checks for the human-notation parser and session env.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/ir/human_parser.hpp"
#include "calc_kernel/c_api.h"

#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& what) {
    if (!condition) {
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }
}

void checkEqual(const std::string& got, const std::string& want,
                const std::string& what) {
    if (got != want) {
        std::cerr << "FAIL: " << what << "\n  got  \"" << got << "\"\n  want \""
                  << want << "\"\n";
        ++failures;
    }
}

} // namespace

int main() {
    using namespace calc_kernel;

    // Persian digits, Unicode symbols and implicit multiplication.
    {
        const auto r = parseHumanMath("\u06F2x + \u06F3 = \u06F0");
        check(r.ok, "Persian digit input parses");
        checkEqual(r.canonical_expr, "2*x + 3 = 0", "Persian digits normalise");
    }

    // Natural integral, derivative, limit and sum sentences.
    {
        const auto r = parseHumanMath("int 0 to 1 x^2 dx");
        check(r.ok, "definite integral parses");
        checkEqual(r.canonical_expr, "integral(x^2, x, 0, 1)",
                   "definite integral rewrites");
    }
    {
        // The notebook accepts the textbook trailing differential on a call:
        // `integral(x^5 + x^2 y)dx` with or without a space before dx.
        const auto r = parseHumanMath("integral(x^5 + x^2 y)dx");
        check(r.ok, "call integral with a trailing differential parses");
        checkEqual(r.canonical_expr, "integral(x^5 + x^2 y, x)",
                   "call integral keeps the integrand intact");
    }
    {
        const auto r = parseHumanMath("\u222B(x^2)dx");
        check(r.ok, "the integral sign with a call parses");
        checkEqual(r.canonical_expr, "integral(x^2, x)",
                   "the integral sign rewrites to a call");
    }
    {
        const auto r = parseHumanMath("integral(x^2) dx from 0 to 1");
        check(r.ok, "a definite call integral parses");
        checkEqual(r.canonical_expr, "integral(x^2, x, 0, 1)",
                   "the from/to limits become a definite integral");
    }
    {
        const auto r = parseHumanMath("d/dx (x^3 * sin(x))");
        check(r.ok, "derivative parses");
        checkEqual(r.canonical_expr, "diff((x^3 * sin(x)), x)",
                   "derivative rewrites");
    }
    {
        const auto r = parseHumanMath("lim x->0 sin(x)/x");
        check(r.ok, "limit parses");
        checkEqual(r.canonical_expr, "lim(sin(x)/x, x->0)", "limit rewrites");
    }
    {
        const auto r = parseHumanMath("sum k=1 to n k^2");
        check(r.ok, "sum parses");
        checkEqual(r.canonical_expr, "sum(k^2, k, 1, n)", "sum rewrites");
    }

    // The common missing-parentheses ambiguity is offered, never applied.
    {
        const auto r = parseHumanMath("1/2x");
        check(r.ok, "ambiguous division parses");
        check(!r.ambiguities.empty(), "ambiguous division is reported");
        if (!r.ambiguities.empty())
            checkEqual(r.ambiguities[0].expression, "1/(2*x)",
                       "ambiguity offers the parenthesised form");
        checkEqual(r.canonical_expr, "1/2*x",
                   "the standard precedence reading stays untouched");
    }

    // Identifiers that end in a digit are call names, not coefficients.
    {
        const auto r = parseHumanMath("stirling2(5,2)");
        checkEqual(r.canonical_expr, "stirling2(5,2)",
                   "digit-ended function names stay intact");
    }
    {
        const auto r = parseHumanMath("1e-5");
        checkEqual(r.canonical_expr, "1e-5",
                   "scientific notation stays intact");
    }
    // A multi-digit number is a coefficient even though its last digit is
    // preceded by another digit.
    {
        const auto r = parseHumanMath("12x + 25(x+1)");
        check(r.ok, "multi-digit implicit multiplication parses");
        checkEqual(r.canonical_expr, "12*x + 25*(x+1)",
                   "multi-digit coefficients get a product sign");
    }

    // Notebook environment: function call and its derivative.
    {
        SessionEnv env;
        env.functions["f"] = FunctionDef{{"x"}, "x^3 - 3*x"};
        env.variables["a"] = "2";
        const auto expanded = expandSessionEnv("solve(f'(x) = a)", env);
        checkEqual(expanded, "solve((diff(x^3 - 3*x, x)) = (2))",
                   "session env expands a defined derivative");
    }
    {
        SessionEnv env;
        env.functions["f"] = FunctionDef{{"x"}, "x^2 + 1"};
        checkEqual(expandSessionEnv("f(3)", env), "((3)^2 + 1)",
                   "session env expands a function call");
        checkEqual(expandSessionEnv("f'(0)", env),
                   "(subs(diff(x^2 + 1, x), x=0))",
                   "session env expands a prime away from the parameter");
        checkEqual(expandSessionEnv("f(sin(x))", env),
                   "((sin(x))^2 + 1)",
                   "session env expands a nested argument");
    }

    // Multi-parameter functions split top-level arguments, substitute all
    // parameters simultaneously and keep nested comma calls intact.
    {
        SessionEnv env;
        env.functions["f"] = FunctionDef{{"x", "y"}, "x^2 + y"};
        checkEqual(expandSessionEnv("f(3, 4)", env), "((3)^2 + (4))",
                   "session env expands a two-parameter function");
        checkEqual(expandSessionEnv("f(g(1, 2), 3)", env),
                   "((g(1, 2))^2 + (3))",
                   "nested comma arguments stay one argument");
        checkEqual(expandSessionEnv("f(3)", env), "f(3)",
                   "a call with the wrong arity is left untouched");

        SessionEnv swap;
        swap.functions["sub"] = FunctionDef{{"x", "y"}, "x - y"};
        checkEqual(expandSessionEnv("sub(y, x)", swap), "((y) - (x))",
                   "arguments substitute simultaneously, not sequentially");
    }

    // A cyclic variable chain must terminate instead of looping forever.
    {
        SessionEnv env;
        env.variables["a"] = "b + 1";
        env.variables["b"] = "a + 1";
        const auto expanded = expandSessionEnv("a", env, /*max_depth=*/8);
        check(!expanded.empty(), "cyclic env terminates with output");
        check(expanded.size() < 100000, "cyclic env is bounded");
    }

    // The JSON form used by the ODE workbench entry shares one decoder with
    // the kernel, so a malformed envelope is rejected rather than ignored.
    {
        std::string expanded;
        check(expandSessionEnvJson(
                  "y' = a*y + f(x)",
                  "{\"variables\":{\"a\":\"2\"},\"functions\":{\"f\":"
                  "{\"params\":[\"x\"],\"body\":\"x + 1\"}}}",
                  &expanded),
              "JSON session env expands");
        check(expanded.find("(2)") != std::string::npos &&
                  expanded.find("x + 1") != std::string::npos,
              "JSON session env substitutes variables and functions");
        check(!expandSessionEnvJson("y' = a*y",
                                    "{\"variables\":{\"bad name\":\"2\"}}",
                                    &expanded),
              "non-identifier session name is rejected");
        check(expandSessionEnvJson(
                  "f(2, 3)",
                  "{\"functions\":{\"f\":{\"params\":[\"x\",\"y\"],"
                  "\"body\":\"x*y + 1\"}}}",
                  &expanded) &&
                  expanded == "((2)*(3) + 1)",
              "JSON session env expands multi-parameter functions");
        check(!expandSessionEnvJson(
                  "f(2)",
                  "{\"functions\":{\"f\":{\"params\":[],\"body\":\"2\"}}}",
                  &expanded),
              "a session function without parameters is rejected");
        check(!expandSessionEnvJson("y' = a*y", "{not json}", &expanded),
              "malformed session env JSON is rejected");
        check(expandSessionEnvJson("y' = a*y", "{}", &expanded) &&
                  expanded == "y' = a*y",
              "an empty env leaves the expression unchanged");
    }

    // The notebook sends the expanded equation to the kernel, so a derivative
    // inside `solve(...)` must be differentiated rather than rejected.
    {
        const char* request =
            "{\"expression\":\"solve(f'(x) = 0)\",\"action\":\"auto\","
            "\"mode\":\"strict_exact\",\"env\":{\"functions\":{\"f\":"
            "{\"params\":[\"x\"],\"body\":\"x^3 - 3*x\"}}}}";
        const char* raw = calc_kernel_eval_json(request);
        const std::string json = raw ? raw : "";
        calc_kernel_free_string(raw);
        check(json.find("\"ok\":true") != std::string::npos,
              "a notebook derivative is solved by the kernel");
        check(json.find("-1") != std::string::npos &&
                  json.find("1") != std::string::npos,
              "the derivative roots are both reported");
    }
    {
        const char* request =
            "{\"expression\":\"solve(diff(x^2, x) = 4)\",\"action\":\"auto\","
            "\"mode\":\"strict_exact\"}";
        const char* raw = calc_kernel_eval_json(request);
        const std::string json = raw ? raw : "";
        calc_kernel_free_string(raw);
        check(json.find("\"ok\":true") != std::string::npos,
              "diff inside an equation is differentiated");
        check(json.find("2") != std::string::npos,
              "the differentiated equation reports its root");
    }

    // The kernel evaluates a multi-parameter session function end-to-end.
    {
        const char* request =
            "{\"expression\":\"f(2, 3)\",\"action\":\"simplify\","
            "\"mode\":\"strict_exact\",\"env\":{\"functions\":{\"f\":"
            "{\"params\":[\"x\",\"y\"],\"body\":\"x^2 + y^2\"}}}}";
        const char* raw = calc_kernel_eval_json(request);
        const std::string json = raw ? raw : "";
        calc_kernel_free_string(raw);
        check(json.find("\"ok\":true") != std::string::npos,
              "the kernel accepts a multi-parameter session function");
        check(json.find("13") != std::string::npos,
              "the multi-parameter call evaluates to 13");
    }

    // Geometry calls keep their argument keys while session values expand.
    {
        SessionEnv env;
        env.variables["a"] = "7";
        env.variables["b"] = "9";
        checkEqual(
            expandSessionEnv("geom_conic_classify(a=1,b=0,c=1,d=2*a,e=b,f=-1)",
                             env),
            "geom_conic_classify(a=1,b=0,c=1,d=2*(7),e=(9),f=-1)",
            "session env keeps geometry keys and expands values");
        const auto parsed = parseHumanMath(
            "geom_line_2d(a1=1,b1=-1,c1=0,a2=1,b2=1,c2=-2,x0=3,y0=0)");
        check(parsed.ok &&
                  parsed.canonical_expr ==
                      "geom_line_2d(a1=1,b1=-1,c1=0,a2=1,b2=1,c2=-2,x0=3,y0=0)",
              "the human parser leaves a geometry key=value call intact");
        const char* request =
            "{\"expression\":\"geom_conic_classify(a=1,b=0,c=1,d=-2,e=0,f=0)\","
            "\"action\":\"auto\",\"mode\":\"strict_exact\","
            "\"env\":{\"variables\":{\"a\":\"5\",\"b\":\"7\",\"c\":\"9\"}}}";
        const char* raw = calc_kernel_eval_json(request);
        const std::string json = raw ? raw : "";
        calc_kernel_free_string(raw);
        check(json.find("\"ok\":true") != std::string::npos &&
                  json.find("\"result_expr\":\"type = circle\"") !=
                      std::string::npos,
              "session variables do not rewrite geometry argument keys");
    }

    if (failures == 0) std::cout << "human_parser_test: ALL PASSED\n";
    return failures == 0 ? 0 : 1;
}
