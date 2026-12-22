// Regression tests for the ODE/PDE passthrough defects (audit P0-07).
#include "calc_kernel/c_api.h"
#include "calc_kernel/ir/human_parser.hpp"
#include "kernel/json.hpp"

#include <iostream>
#include <string>

using calc_kernel::detail::Json;

static int failures = 0;
static int checks = 0;

static void expect(bool ok, const std::string& what) {
    ++checks;
    if (!ok) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static Json eval(const std::string& expression, const std::string& action,
                 const std::string& mode = "strict_exact",
                 const std::string& x = "x") {
    const std::string request =
        "{\"expression\":" + calc_kernel::detail::quoteJson(expression) +
        ",\"action\":" + calc_kernel::detail::quoteJson(action) +
        ",\"mode\":" + calc_kernel::detail::quoteJson(mode) + ",\"x\":" +
        calc_kernel::detail::quoteJson(x) + "}";
    const char* raw = calc_kernel_eval_json(request.c_str());
    Json out;
    std::string err;
    if (!raw || !calc_kernel::detail::parseJson(raw, &out, &err)) {
        ++failures;
        std::cout << "FAIL: bad JSON response for " << expression << " (" << err
                  << ")\n";
        if (raw) calc_kernel_free_string(raw);
        return out;
    }
    calc_kernel_free_string(raw);
    return out;
}

static std::string field(const Json& j, const std::string& key) {
    return j.str(key);
}

static bool flag(const Json& j, const std::string& key) {
    const Json* v = j.get(key);
    return v && v->kind == Json::Kind::Bool && v->boolean;
}

static size_t stepCount(const Json& j) {
    const Json* steps = j.get("steps");
    return steps && steps->isArray() ? steps->array.size() : 0;
}

int main() {
    {
        // Raw ODE syntax with an explicit action must bypass the human parser
        // and reach solveODE unchanged.
        const Json r = eval("y' + 2*y = 4, y(0) = 1", "ode");
        expect(flag(r, "ok"), "P0-07 raw action ode is accepted");
        expect(flag(r, "closed_form"), "P0-07 raw action ode is a closed form");
        const std::string expr = field(r, "result_expr");
        expect(expr.find("exp(-2*x)") != std::string::npos ||
                   expr.find("exp(-2x)") != std::string::npos,
               "P0-07 raw ode returns the applied solution, got " + expr);
        expect(stepCount(r) > 0, "P0-07 ODE steps are bridged into proof");
    }
    {
        const Json r = eval("y' = y", "dsolve");
        expect(flag(r, "ok") && flag(r, "closed_form"),
               "P0-07 dsolve alias reaches the ODE solver");
        expect(field(r, "result_expr").find("exp(x)") != std::string::npos,
               "P0-07 dsolve returns C*exp(x)");
    }
    {
        // A wrapped call with a symbolic initial condition must return the
        // explicit solution rather than the implicit ln|y| - x form.
        const Json r = eval("ode(y' - y = 0, y(1) = 2)", "auto");
        expect(flag(r, "ok"), "P0-07 wrapped ode(...) is handled");
        const std::string expr = field(r, "result_expr");
        expect(expr.find("2*exp(x - 1)") != std::string::npos,
               "P0-07 bridge prefers explicitY, got " + expr);
        expect(expr.find("ln") == std::string::npos,
               "P0-07 bridge does not return the implicit LHS");
    }
    {
        // An implicit solution carries the integration constant marker.
        const Json r = eval("y' = y^3", "ode");
        expect(flag(r, "ok"), "P0-07 implicit ODE is handled");
        const std::string expr = field(r, "result_expr");
        expect(expr.find("= C") != std::string::npos,
               "P0-07 implicit solution is labelled = C, got " + expr);
    }
    {
        // Under strict_exact the kernel blocks numeric_only.  The explicit
        // numeric mode exposes the RHS of the ODE fallback.
        const Json r = eval("y'' = y' + y^2", "ode", "explicit_numeric");
        expect(flag(r, "ok") && flag(r, "numeric_only") &&
                   !flag(r, "closed_form"),
               "P0-07 numeric fallback is labelled numeric_only");
        expect(field(r, "result_expr").find("y^2") != std::string::npos,
               "P0-07 numeric fallback exposes its RHS, got " +
                   field(r, "result_expr"));
        const Json blocked = eval("y'' = y' + y^2", "ode", "strict_exact");
        expect(!flag(blocked, "numeric_only") && !flag(blocked, "closed_form") &&
                   field(blocked, "diagnostic_code").find("numeric_blocked") !=
                       std::string::npos,
               "P0-07 strict mode blocks the numeric fallback");
    }
    {
        const Json r = eval("y = x*(y')^2 + y'", "ode");
        expect(flag(r, "ok"), "P0-07 Lagrange equation is handled");
        expect(field(r, "result_expr").find("x(p) =") != std::string::npos &&
                   field(r, "result_expr").find("y(p) =") != std::string::npos,
               "P0-07 parametric solution is reported, got " +
                   field(r, "result_expr"));
    }
    {
        const Json r = eval("u_x + u_y = 0", "ode");
        expect(!flag(r, "closed_form"), "P0-07 unsupported ODE reports failure");
        expect(!field(r, "diagnostic_code").empty(),
               "P0-07 unsupported ODE carries a diagnostic code");
    }
    {
        const std::string pdeInput =
            "u_t = u_xx, u(0,t)=0, u(1,t)=0, u(x,0)=sin(pi*x)";
        const Json raw = eval(pdeInput, "pde");
        expect(flag(raw, "ok"), "P0-07 raw action pde is accepted");
        expect(field(raw, "result_expr") == "exp(-t*pi^2)*sin(pi*x)",
               "P0-07 raw pde returns the Fourier mode, got " +
                   field(raw, "result_expr"));
        const Json wrapped = eval("pde(" + pdeInput + ")", "auto");
        expect(flag(wrapped, "ok") && field(wrapped, "action") == "pde",
               "P0-07 wrapped pde(...) dispatches to the PDE solver");
        expect(stepCount(raw) > 0, "P0-07 PDE steps are bridged");
    }
    {
        const Json r = eval("ode_system(\"y2; -y1\", \"1; 0\", 0, pi, \"dop853\")",
                            "ode_system", "explicit_numeric");
        expect(flag(r, "ok"), "ode_system bridge handles a general system");
        expect(flag(r, "numeric_only") && !flag(r, "closed_form"),
               "ode_system bridge marks the answer numerical");
        expect(field(r, "result_expr").find("y1(") != std::string::npos &&
                   field(r, "result_expr").find("y2(") != std::string::npos,
               "ode_system bridge reports every component, got " +
                   field(r, "result_expr"));
        expect(stepCount(r) > 0, "ode_system bridge carries proof steps");
        const Json autoCall =
            eval("ode_system(\"y2; -y1\", \"1; 0\", 0, 1)", "auto",
                 "explicit_numeric");
        expect(flag(autoCall, "ok") &&
                   field(autoCall, "result_expr").find("y1(") != std::string::npos,
               "ode_system auto call is recognized by the human parser");
    }
    {
        // The parser must not treat ode/dsolve/pde as shadowable session
        // variables, otherwise `ode(...)` stops being a function call.
        calc_kernel::SessionEnv env;
        const char* names[] = {"ode", "dsolve", "ode_system", "pde"};
        for (const char* name : names) env.variables[name] = "99";
        for (const char* name : names) {
            const std::string expr = std::string(name) + "(x)";
            expect(calc_kernel::expandSessionEnv(expr, env) == expr,
                   std::string("P0-07 session variable does not shadow ") +
                       name);
        }
    }

    std::cout << (checks - failures) << "/" << checks
              << " DE bridge checks passed\n";
    if (failures) return 1;
    std::cout << "All DE bridge tests passed\n";
    return 0;
}
