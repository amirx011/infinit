// infinit — calc_kernel contract and accuracy tests.
// SPDX-License-Identifier: Apache-2.0
#include "calc_kernel/c_api.h"
#include "calc_kernel/ir/math_ir.hpp"

#include "kernel/geometry_actions.hpp"
#include "kernel/internal.hpp"
#include "kernel/json.hpp"
#include "kernel/plugins.hpp"
#include "kernel/wide_math.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using calc_kernel::detail::Json;

static int failures = 0;
static int checks = 0;

static Json eval(const std::string& expression, const std::string& action = "auto",
                 const std::string& mode = "strict_exact", const std::string& x = "x") {
    std::string request = "{\"expression\":" + calc_kernel::detail::quoteJson(expression) +
                          ",\"action\":" + calc_kernel::detail::quoteJson(action) +
                          ",\"mode\":" + calc_kernel::detail::quoteJson(mode) +
                          ",\"x\":" + calc_kernel::detail::quoteJson(x) + "}";
    const char* raw = calc_kernel_eval_json(request.c_str());
    Json out;
    std::string err;
    if (!raw || !calc_kernel::detail::parseJson(raw, &out, &err)) {
        ++failures;
        std::cout << "FAIL: bad JSON response for " << expression << " (" << err << ")\n";
        if (raw) calc_kernel_free_string(raw);
        return out;
    }
    calc_kernel_free_string(raw);
    return out;
}

static std::string field(const Json& j, const std::string& key) { return j.str(key); }
static bool flag(const Json& j, const std::string& key) {
    const Json* v = j.get(key);
    return v && v->kind == Json::Kind::Bool && v->boolean;
}

static std::vector<std::string> strings(const Json& j, const std::string& key) {
    std::vector<std::string> out;
    const Json* v = j.get(key);
    if (v && v->isArray()) {
        for (const auto& item : v->array)
            if (item.isString()) out.push_back(item.text);
    }
    return out;
}

static bool hasRule(const Json& r, const std::string& rule) {
    const Json* steps = r.get("steps");
    if (!steps || !steps->isArray()) return false;
    for (const auto& step : steps->array) {
        if (step.str("rule_id") == rule) return true;
    }
    return false;
}

static void check(const Json& j, const std::string& expression,
                  const std::string& expected, const std::string& what) {
    ++checks;
    const std::string got = field(j, "result_expr");
    if (got != expected) {
        ++failures;
        std::cout << "FAIL: " << what << " [" << expression << "] got '" << got
                  << "' want '" << expected << "'\n";
    }
}

static void expect(bool ok, const std::string& what) {
    ++checks;
    if (!ok) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

int main() {
    // ---------------------------------------------------------- IR round-trip
    {
        std::string req = "{\"ir\":{\"kind\":\"add\",\"args\":["
                          "{\"kind\":\"pow\",\"args\":[{\"kind\":\"symbol\",\"name\":\"x\"},"
                          "{\"kind\":\"number\",\"value\":\"2\"}]},"
                          "{\"kind\":\"number\",\"value\":\"-1\"}]},"
                          "\"action\":\"expand\"}";
        const char* raw = calc_kernel_eval_json(req.c_str());
        Json out;
        std::string err;
        expect(raw && calc_kernel::detail::parseJson(raw, &out, &err), "IR request parses");
        if (raw) calc_kernel_free_string(raw);
        expect(flag(out, "ok"), "IR request is handled");
    }

    // ---------------------------------------------------------- number theory
    check(eval("sqrt(72)"), "sqrt(72)", "6*sqrt(2)", "radical simplification");
    check(eval("sqrt(3 + 2*sqrt(2))"), "sqrt(3 + 2*sqrt(2))", "sqrt(2) + 1",
          "quadratic radical denesting");
    check(eval("gcd(462, 1071)"), "gcd(462, 1071)", "21", "extended gcd");
    check(eval("prime_factor(360)"), "prime_factor(360)", "2^3 * 3^2 * 5",
          "prime factorization");

    // ------------------------------------------------------- discrete actions
    check(eval("comb(10,3)"), "comb(10,3)", "120", "binomial coefficient");
    check(eval("perm(10,3)"), "perm(10,3)", "720", "permutation count");
    check(eval("stirling2(5,2)"), "stirling2(5,2)", "15",
          "Stirling number of the second kind");
    check(eval("bell(5)"), "bell(5)", "52", "Bell number");
    check(eval("catalan(10)"), "catalan(10)", "16796", "Catalan number");
    check(eval("partition(100)"), "partition(100)", "190569292",
          "integer partition number");
    check(eval("crt(2,3;3,5)"), "crt(2,3;3,5)", "8",
          "general CRT with coprime moduli");
    check(eval("crt(1,4;3,6)"), "crt(1,4;3,6)", "9",
          "general CRT with non-coprime moduli");
    check(eval("modinv(3,11)"), "modinv(3,11)", "4", "modular inverse");
    check(eval("recurrence(1,1;0,1;10)"), "recurrence(1,1;0,1;10)", "55",
          "Fibonacci through the recurrence action");

    {
        Json r = eval("truth_table(a & b)");
        expect(flag(r, "closed_form"), "truth table is exact");
        const std::string text = field(r, "result_expr");
        expect(text.find("satisfiable=true") != std::string::npos,
               "AND is satisfiable");
        expect(text.find("minimal=a & b") != std::string::npos,
               "minimal SOP of AND");
    }
    {
        Json r = eval("truth_table(a | !a)");
        expect(field(r, "result_expr").find("tautology=true") != std::string::npos,
               "excluded middle is reported as a tautology");
    }

    check(eval("graph_shortest(4;0-1:1,1-2:2,0-2:5;0;2)"),
          "graph_shortest",
          "distance=3; path=0->1->2", "Dijkstra shortest path");
    check(eval("graph_mst(3;0-1:1,1-2:2,0-2:5)"), "graph_mst",
          "weight=3; edges=0-1,1-2:2", "Kruskal minimum spanning tree");
    check(eval("graph_maxflow(4;0-1:3,0-2:2,1-2:1,1-3:2,2-3:3;0;3)"),
          "graph_maxflow", "5", "Edmonds–Karp maximum flow");
    check(eval("graph_trees(3;0-1,1-2,0-2)"), "graph_trees", "3",
          "Kirchhoff spanning tree count");

    // ------------------------------------------------ probability & statistics
    check(eval("bayes(1/3,2/3;1/2,1/4)"), "bayes", "posterior=[1/2,1/2]",
          "Bayes posterior");
    check(eval("total_prob(1/3,2/3;1/2,1/4)"), "total_prob", "1/3",
          "law of total probability");
    check(eval("binom_pmf(10,5,1/2)"), "binom_pmf", "63/256",
          "binomial PMF is exact");
    check(eval("binom_cdf(10,5,1/2)"), "binom_cdf", "319/512",
          "binomial CDF is exact");
    check(eval("geom_pmf(3,1/2)"), "geom_pmf", "1/8", "geometric PMF");
    check(eval("geom_cdf(3,1/2)"), "geom_cdf", "7/8", "geometric CDF");
    check(eval("negbinom_pmf(3,2,1/2)"), "negbinom_pmf", "1/8",
          "negative binomial PMF");
    check(eval("hypergeom_pmf(10,5,3,2)"), "hypergeom_pmf", "5/12",
          "hypergeometric PMF");
    check(eval("mgf_binom(2,1/2)"), "mgf_binom", "1/4*(exp(t) + 1)^2",
          "binomial MGF is symbolic and exact");

    {
        Json r = eval("binom_pmf(10,5,1/2)");
        expect(flag(r, "closed_form") && !flag(r, "numeric_only"),
               "an exact PMF is a closed form, never numeric-only");
    }
    // A numeric result is refused in StrictExact and reported with a clear
    // diagnostic instead of a silent approximation.
    {
        Json r = eval("norm_cdf(1.96)");
        expect(field(r, "diagnostic_code") ==
                   "policy_violation.numeric_blocked_in_general_calc",
               "StrictExact blocks a numeric-only normal CDF");
    }
    {
        Json r = eval("norm_cdf(1.96)", "auto", "explicit_numeric");
        expect(flag(r, "numeric_only") && !flag(r, "closed_form"),
               "a normal CDF is numeric-only in explicit mode");
        expect(std::fabs(std::stod(field(r, "result_expr")) -
                         0.9750021048517795) < 1e-9,
               "the normal CDF at 1.96");
    }
    {
        Json r = eval("norm_quantile(0.975)", "auto", "explicit_numeric");
        expect(flag(r, "numeric_only"), "a normal quantile is numeric-only");
        expect(std::fabs(std::stod(field(r, "result_expr")) -
                         1.959963984540054) < 1e-9,
               "the 97.5th normal quantile");
    }
    {
        Json r = eval("poisson_cdf(3,2)", "auto", "explicit_numeric");
        expect(flag(r, "numeric_only"), "a Poisson CDF is numeric-only");
    }
    {
        Json r = eval("t_cdf(2.228138851986274,10)", "auto",
                      "explicit_numeric");
        expect(flag(r, "numeric_only"), "a t CDF is numeric-only");
        expect(std::fabs(std::stod(field(r, "result_expr")) - 0.975) < 1e-8,
               "the t 97.5% point with 10 df");
    }
    {
        Json r = eval("chi2_cdf(3.841458820694124,1)", "auto",
                      "explicit_numeric");
        expect(std::fabs(std::stod(field(r, "result_expr")) - 0.95) < 1e-8,
               "the chi-square 95% point with 1 df");
    }
    {
        Json r = eval("describe(2,4,4,4,5,5,7,9)", "auto", "explicit_numeric");
        expect(flag(r, "numeric_only"), "descriptive statistics are numeric");
        expect(field(r, "result_expr").find("mean=5") != std::string::npos,
               "the sample mean is five");
        expect(field(r, "result_expr").find("n=8") != std::string::npos,
               "the sample size is reported");
    }
    {
        Json r = eval("pearson(1,2,3,4,5;2,4,6,8,10)", "auto",
                      "explicit_numeric");
        expect(std::fabs(std::stod(field(r, "result_expr")) - 1.0) < 1e-9,
               "a perfect line has Pearson r = 1");
    }
    {
        Json r = eval("linreg(1,2,3,4,5;2,4,6,8,10)", "auto",
                      "explicit_numeric");
        expect(field(r, "result_expr").find("slope=2") != std::string::npos,
               "the OLS slope is two");
        expect(field(r, "result_expr").find("r2=1") != std::string::npos,
               "a perfect line has R^2 = 1");
    }
    {
        Json r = eval("ttest1(1,2,3,4,5;3)", "auto", "explicit_numeric");
        expect(flag(r, "numeric_only"), "a t-test is numeric-only");
        expect(field(r, "result_expr").find("statistic=0") != std::string::npos,
               "the t statistic at the mean is zero");
    }
    {
        Json r = eval("chisq_gof(10,20,30;20,20,20)", "auto",
                      "explicit_numeric");
        expect(field(r, "result_expr").find("statistic=10") != std::string::npos,
               "the goodness-of-fit statistic");
        expect(field(r, "result_expr").find("df=2") != std::string::npos,
               "two degrees of freedom");
    }
    check(eval("moments(binomial;10,1/2)"), "moments",
          "mean=5; variance=5/2; skewness=0; excess_kurtosis=-0.2",
          "exact binomial moments");
    {
        Json r = eval("moments(binomial;10,1/2)");
        expect(flag(r, "closed_form"), "exact moments are a closed form");
        expect(field(r, "result_expr").find("variance=5/2") != std::string::npos,
               "the binomial variance is exact");
    }
    {
        Json r = eval("moments(poisson;4)", "auto", "explicit_numeric");
        expect(flag(r, "numeric_only"), "Poisson moments are numeric-only");
        expect(field(r, "result_expr").find("mean=4") != std::string::npos,
               "the Poisson mean is lambda");
    }
    {
        Json r = eval("markov(2;7/10,3/10;2/5,3/5)");
        expect(flag(r, "closed_form") && !flag(r, "numeric_only"),
               "a stationary distribution is exact");
        expect(field(r, "result_expr").find("4/7") != std::string::npos,
               "pi_1 = 4/7");
        expect(field(r, "result_expr").find("3/7") != std::string::npos,
               "pi_2 = 3/7");
    }
    {
        Json r = eval("markov_power(2;7/10,3/10;2/5,3/5;2)");
        expect(field(r, "result_expr").find("61/100") != std::string::npos,
               "P^2[0][0] = 61/100");
    }

    // ------------------------------------------------------------- polynomial
    check(eval("factor(x^2 - 1)", "factor"), "factor(x^2 - 1)", "(x - 1)*(x + 1)",
          "difference of squares");
    check(eval("factor(x^4 - 16)", "factor"), "factor(x^4 - 16)",
          "(x - 2)*(x + 2)*(x^2 + 4)", "quartic factorization");
    check(eval("expand((x+1)^3)", "expand"), "expand((x+1)^3)", "x^3 + 3*x^2 + 3*x + 1",
          "binomial expansion");

    // --------------------------------------------------------------- solveset
    {
        Json r = eval("x^2 - 5*x + 6 = 0");
        expect(flag(r, "closed_form"), "quadratic is exact");
        const Json* sols = r.get("finite_solutions");
        expect(sols && sols->isArray() && sols->array.size() == 2,
               "quadratic has two solutions");
        if (sols && sols->array.size() == 2) {
            expect(sols->array[0].text == "2" && sols->array[1].text == "3",
                   "quadratic roots are 2 and 3");
        }
    }
    {
        Json r = eval("(x^2 - 1)/(x - 1) = 0");
        const Json* sols = r.get("finite_solutions");
        expect(sols && sols->array.size() == 1 && sols->array[0].text == "-1",
               "rational equation filters the removable root");
    }
    {
        Json r = eval("sqrt(x + 2) = x");
        const Json* sols = r.get("finite_solutions");
        expect(sols && sols->array.size() == 1 && sols->array[0].text == "2",
               "radical equation rejects the extraneous root");
    }
    {
        Json r = eval("x^2 - 1 > 0", "inequality");
        expect(flag(r, "closed_form"), "inequality is exact");
        expect(field(r, "solution_set").find("\\infty") != std::string::npos,
               "inequality has unbounded intervals");
    }
    {
        Json r = eval("sin(x) = 0");
        expect(flag(r, "closed_form"), "trig equation is exact");
        expect(field(r, "solution_set").find("\\pi\\,k") != std::string::npos,
               "trig equation returns an image set");
    }
    {
        Json r = eval("2^x = 8");
        const Json* sols = r.get("finite_solutions");
        expect(flag(r, "closed_form") && sols && sols->array.size() == 1 &&
                   sols->array[0].text == "3",
               "exponential equation inverts exactly");
    }
    {
        Json r = eval("exp(x) + exp(-x) = 3");
        const Json* sols = r.get("finite_solutions");
        expect(flag(r, "closed_form") && sols && sols->array.size() == 2,
               "exponential polynomial has two exact roots");
    }
    {
        Json r = eval("2^x + 2^(-x) = 5/2");
        const Json* sols = r.get("finite_solutions");
        expect(flag(r, "closed_form") && sols && sols->array.size() == 2 &&
                   sols->array[0].text == "-1" && sols->array[1].text == "1",
               "mixed-base exponential polynomial is exact");
    }
    {
        Json r = eval("ln(x) + ln(x + 1) = 0");
        const Json* sols = r.get("finite_solutions");
        expect(flag(r, "closed_form") && sols && sols->array.size() == 1 &&
                   sols->array[0].text == "(sqrt(5) - 1)/2",
               "log equation keeps only the positive-domain root");
    }
    {
        Json r = eval("exp(x) = -1");
        expect(flag(r, "closed_form") && field(r, "result_expr") == "\\varnothing",
               "exponential with no real root is reported exactly");
    }

    // ----------------------------------------------------------------- limits
    check(eval("lim(sin(x)/x, x->0)"), "lim(sin(x)/x, x->0)", "1", "sin(x)/x at 0");
    check(eval("lim((1-cos(x))/x^2, x->0)"), "lim((1-cos(x))/x^2, x->0)", "1/2",
          "(1-cos x)/x^2 at 0");
    check(eval("lim(exp(x)/x^100, x->inf)"), "lim(exp(x)/x^100, x->inf)", "inf",
          "exponential dominates a power");
    check(eval("lim(sin(x)/x, x->inf)"), "lim(sin(x)/x, x->inf)", "0",
          "bounded over x");
    check(eval("lim((1 + 1/x)^x, x->inf)"), "lim((1 + 1/x)^x, x->inf)", "e",
          "(1+1/x)^x tends to e");
    check(eval("lim(log(x)/x, x->inf)"), "lim(log(x)/x, x->inf)", "0",
          "logarithm is slower than x");
    check(eval("lim(x^(1/x), x->inf)"), "lim(x^(1/x), x->inf)", "1",
          "x^(1/x) tends to 1");
    {
        Json r = eval("lim(sin(x), x->inf)");
        expect(!flag(r, "closed_form"), "oscillation has no limit");
        expect(field(r, "diagnostic_code") == "dne.oscillating",
               "oscillation diagnostic");
    }
    check(eval("lim(atan(x), x->inf)"), "lim(atan(x), x->inf)", "1/2*pi",
          "arctangent at infinity");
    check(eval("lim(atan(x), x->-inf)"), "lim(atan(x), x->-inf)", "-1/2*pi",
          "arctangent at negative infinity");
    check(eval("lim(tanh(x), x->inf)"), "lim(tanh(x), x->inf)", "1",
          "hyperbolic tangent saturates");
    check(eval("lim(tanh(x), x->-inf)"), "lim(tanh(x), x->-inf)", "-1",
          "hyperbolic tangent at negative infinity");
    check(eval("lim(erf(x), x->inf)"), "lim(erf(x), x->inf)", "1",
          "error function at infinity");
    check(eval("lim(ln(x) - ln(x + 1), x->inf)"), "lim(ln(x) - ln(x + 1), x->inf)",
          "0", "difference of logarithms tends to zero");
    check(eval("lim((tan(x) - x)/x^3, x->0)"), "lim((tan(x) - x)/x^3, x->0)",
          "1/3", "quadratic cancellation in tan(x) - x");
    check(eval("lim((sin(x) - tan(x))/x^3, x->0)"),
          "lim((sin(x) - tan(x))/x^3, x->0)", "-1/2",
          "reciprocal series sign in sin(x) - tan(x)");
    check(eval("lim((exp(x) - 1 - x)/x^2, x->0)"),
          "lim((exp(x) - 1 - x)/x^2, x->0)", "1/2",
          "exponential series divides by the factorial");
    check(eval("lim((x - sin(x))/x^3, x->0)"), "lim((x - sin(x))/x^3, x->0)",
          "1/6", "sine series alternates signs");
    check(eval("lim((ln(1 + x) - x)/x^2, x->0)"),
          "lim((ln(1 + x) - x)/x^2, x->0)", "-1/2",
          "logarithm series alternates signs");
    check(eval("lim((sqrt(1 + x) - 1 - x/2)/x^2, x->0)"),
          "lim((sqrt(1 + x) - 1 - x/2)/x^2, x->0)", "-1/8",
          "binomial series keeps the second-order term");
    check(eval("lim(exp(x)/x^x, x->inf)"), "lim(exp(x)/x^x, x->inf)", "0",
          "x^x outgrows exp(x)");
    check(eval("lim(1/x, x->0-)"), "lim(1/x, x->0-)", "-inf",
          "left-hand finite limit keeps its direction");
    check(eval("lim(abs(x)/x, x->0-)"), "lim(abs(x)/x, x->0-)", "-1",
          "left-hand absolute value keeps its sign");

    // ------------------------------------------------------------- integration
    check(eval("integral(x^2, x)"), "integral(x^2, x)", "1/3*x^3", "power rule");
    check(eval("integral(x^2, x, 0, 1)"), "integral(x^2, x, 0, 1)", "1/3",
          "definite power integral");
    {
        Json r = eval("integral(1/x^2, x, -1, 1)");
        expect(field(r, "diagnostic_code") == "integral.divergent",
               "interior singularity is divergent");
    }
    {
        Json r = eval("integral(exp(-x^2), x)");
        expect(flag(r, "closed_form"), "Gaussian integral is exact through erf");
        expect(field(r, "result_expr").find("erf") != std::string::npos,
               "Gaussian integral returns erf");
    }
    {
        Json r = eval("integral(sin(x^2), x)");
        expect(!flag(r, "closed_form"), "non-elementary integral reports no closed form");
        expect(field(r, "diagnostic_code") == "exact.non_elementary",
               "non-elementary diagnostic");
    }
    {
        Json r = eval("integral(1/(1+x^4), x, 0, 1)");
        expect(flag(r, "closed_form"), "even quartic denominator is exact");
        expect(field(r, "result_expr").find("atan") != std::string::npos,
               "even quartic answer carries arctangents");
    }
    {
        Json r = eval("integral(1/x, x, 0, 1)");
        expect(field(r, "diagnostic_code") == "integral.divergent",
               "endpoint singularity is divergent");
    }
    {
        Json r = eval("integral(tan(x), x, 0, pi/2)");
        expect(field(r, "diagnostic_code") == "integral.divergent",
               "tangent pole at the upper bound is divergent");
    }
    {
        Json r = eval("integral(exp(-x^2), x, -inf, inf)");
        expect(flag(r, "closed_form"), "Gaussian integral over the real line");
        expect(field(r, "result_expr") == "sqrt(pi)",
               "Gaussian integral equals sqrt(pi)");
    }

    // ------------------------------------------------------------- exact sums
    check(eval("sum(1/n^2, n=1, inf)"), "sum(1/n^2, n=1, inf)", "1/6*pi^2",
          "Basel p-series");
    check(eval("sum(1/n^4, n=1, inf)"), "sum(1/n^4, n=1, inf)", "1/90*pi^4",
          "fourth p-series");
    check(eval("sum((1/2)^n, n=0, inf)"), "sum((1/2)^n, n=0, inf)", "2",
          "geometric series");
    check(eval("sum((1/3)^n, n=1, inf)"), "sum((1/3)^n, n=1, inf)", "1/2",
          "geometric series from n = 1");
    check(eval("sum(n, n=1, 100)"), "sum(n, n=1, 100)", "5050",
          "finite arithmetic sum");
    check(eval("sum(n^2, n=1, 10)"), "sum(n^2, n=1, 10)", "385",
          "finite polynomial sum");
    check(eval("sum(2, n=1, 4)"), "sum(2, n=1, 4)", "8", "finite constant sum");
    check(eval("sum((1/2)^n, n=0, 5)"), "sum((1/2)^n, n=0, 5)", "63/32",
          "finite geometric sum");
    {
        Json r = eval("sum(1/n^3, n=1, inf)");
        expect(!flag(r, "closed_form"), "odd p-series reports no closed form");
        expect(field(r, "diagnostic_code") == "exact.no_closed_form_sum",
               "odd p-series diagnostic");
        expect(!flag(r, "numeric_only"), "summation never falls back to numbers");
    }

    // -------------------------------------------------- trigonometric rules
    check(eval("simplify(sin(2*x) - 2*sin(x)*cos(x))"),
          "simplify(sin(2*x) - 2*sin(x)*cos(x))", "0", "double-angle identity");
    check(eval("simplify(cos(2*x) - (cos(x)^2 - sin(x)^2))"),
          "simplify(cos(2*x) - (cos(x)^2 - sin(x)^2))", "0",
          "cosine double-angle identity");
    check(eval("simplify(tan(x)*cos(x))"), "simplify(tan(x)*cos(x))", "sin(x)",
          "tangent reduces to sine");
    check(eval("simplify(sec(x)^2 - tan(x)^2)"),
          "simplify(sec(x)^2 - tan(x)^2)", "1", "Pythagorean secant identity");
    check(eval("simplify(cos(x + pi) + cos(x))"),
          "simplify(cos(x + pi) + cos(x))", "0", "phase shift by pi");
    check(eval("simplify(sin(x + pi/2) - cos(x))"),
          "simplify(sin(x + pi/2) - cos(x))", "0", "phase shift by pi/2");
    check(eval("simplify(sin(pi/6))"), "simplify(sin(pi/6))", "1/2",
          "special angle");
    check(eval("simplify(asin(1))"), "simplify(asin(1))", "1/2*pi",
          "exact arcsine at one");
    check(eval("simplify(acos(-1/2))"), "simplify(acos(-1/2))", "2/3*pi",
          "exact arccosine at minus one half");

    // ------------------------------------------------ equation coverage
    check(eval("x^3 - x = 0"), "x^3 - x = 0", "\\{-1,\\ 0,\\ 1\\}",
          "cubic keeps its rational roots");
    check(eval("x^4 - 5*x^2 + 4 = 0"), "x^4 - 5*x^2 + 4 = 0",
          "\\{-2,\\ -1,\\ 1,\\ 2\\}", "quartic rational roots");
    check(eval("abs(x - 1) = 3"), "abs(x - 1) = 3", "\\{-2,\\ 4\\}",
          "absolute value equation");
    check(eval("log(x, 10) = 3"), "log(x, 10) = 3", "\\{1000\\}",
          "logarithm in a base");
    check(eval("ln(1/x) = 1"), "ln(1/x) = 1", "\\{1/e\\}",
          "logarithm of a reciprocal");
    check(eval("1/x < 2"), "1/x < 2",
          "(-\\infty,0) \\cup (\\frac{1}{2},\\infty)",
          "rational inequality with a pole");
    check(eval("x^2 - 1 <= 0"), "x^2 - 1 <= 0", "[-1,1]",
          "non-strict inequality keeps its endpoints");
    check(eval("abs(x) < 2"), "abs(x) < 2", "(-2,2)",
          "absolute value inequality reduces to a square");
    check(eval("abs(x) >= 2"), "abs(x) >= 2",
          "(-\\infty,-2] \\cup [2,\\infty)",
          "non-strict absolute value inequality");
    check(eval("2*abs(x) + 1 <= 5"), "2*abs(x) + 1 <= 5", "[-2,2]",
          "scaled absolute value inequality");
    check(eval("abs(x) <= 0"), "abs(x) <= 0", "\\{0\\}",
          "absolute value bounded by zero is a single point");
    check(eval("abs(x) > -1"), "abs(x) > -1", "(-\\infty,\\infty)",
          "absolute value exceeds a negative bound everywhere");
    check(eval("abs(x^2 - 1) <= 3"), "abs(x^2 - 1) <= 3", "[-2,2]",
          "absolute value of a polynomial");
    check(eval("x^2 - 2 < 0"), "x^2 - 2 < 0", "(-\\sqrt{2},\\sqrt{2})",
          "irrational critical points stay exact");
    check(eval("x^2 - 3 >= 0"), "x^2 - 3 >= 0",
          "(-\\infty,-\\sqrt{3}] \\cup [\\sqrt{3},\\infty)",
          "irrational endpoints keep their brackets");
    check(eval("abs(x^2 - 2) < 1"), "abs(x^2 - 2) < 1",
          "(-\\sqrt{3},-1) \\cup (1,\\sqrt{3})",
          "absolute value with an irrational boundary");
    check(eval("1/(x^2 - 2) < 0"), "1/(x^2 - 2) < 0",
          "(-\\sqrt{2},\\sqrt{2})",
          "irrational poles in a rational inequality");
    check(eval("(x^2 - 2)^2 <= 0"), "(x^2 - 2)^2 <= 0",
          "\\{-\\sqrt{2}\\} \\cup \\{\\sqrt{2}\\}",
          "even multiplicity roots become isolated points");
    check(eval("sin(x) + cos(x) = 0"), "sin(x) + cos(x) = 0",
          "-1/4*pi + pi*k", "homogeneous sine/cosine equation");
    {
        Json r = eval("cos(x)^2 = 1/4");
        expect(flag(r, "closed_form"), "squared trigonometric equation is exact");
        expect(field(r, "solution_set").find("2\\pi\\,k") != std::string::npos,
               "squared trigonometric equation returns an image set");
    }
    {
        Json r = eval("x^4 - 10*x^2 + 1 = 0");
        expect(flag(r, "closed_form"), "biquadratic equation is exact");
        const Json* sols = r.get("finite_solutions");
        expect(sols && sols->array.size() == 4, "biquadratic has four real roots");
    }

    // --------------------------------------------------- audit regressions
    check(eval("9^2"), "9^2", "81", "integer powers are powers, not roots");
    check(eval("8^(1/3)"), "8^(1/3)", "2", "rational radicals are simplified");
    check(eval("apart(1/(x - 1)^2)"), "apart(1/(x - 1)^2)", "1/(x - 1)^2",
          "apart keeps a repeated denominator");
    check(eval("apart(1/(x*(x^2 + 1)))"), "apart(1/(x*(x^2 + 1)))",
          "1/x - x/(x^2 + 1)", "apart uses the right quadratic numerator");
    check(eval("1/(x-1)^2 < 0"), "1/(x-1)^2 < 0", "\\varnothing",
          "an even pole has no negative values");
    check(eval("abs(1/x) >= 0"), "abs(1/x) >= 0",
          "(-\\infty,0) \\cup (0,\\infty)", "absolute value excludes the pole");
    check(eval("sin(pi/6)"), "sin(pi/6)", "1/2", "special angle in pi");
    check(eval("sin(1/6)"), "sin(1/6)", "sin(1/6)", "plain radians stay symbolic");
    check(eval("cos(1/2)"), "cos(1/2)", "cos(1/2)", "plain radians stay symbolic");
    {
        Json r = eval("sin(2*x) = 1/2");
        expect(field(r, "solution_set").find("\\pi\\,k") != std::string::npos,
               "trig period follows the argument's slope");
    }
    check(eval("limit((1/(1 + 1/x) - 1 + 1/x)*x^2, x, oo)"),
          "limit((1/(1 + 1/x) - 1 + 1/x)*x^2, x, oo)", "1",
          "series of a negative power");
    check(eval("limit((1/(1+1/x)^2 - 1 + 2/x)*x^2, x, oo)"),
          "limit((1/(1+1/x)^2 - 1 + 2/x)*x^2, x, oo)", "3",
          "series of a squared negative power");
    check(eval("integral(tan(x), x, 0, pi)"), "integral(tan(x), x, 0, pi)",
          "divergent", "a trigonometric interior pole is divergent");
    check(eval("integral(1/sqrt(x), x, 0, 1)"), "integral(1/sqrt(x), x, 0, 1)", "2",
          "an integrable endpoint singularity converges");
    check(eval("product(k, k, 1, 5)"), "product(k, k, 1, 5)", "120",
          "finite product");
    check(eval("product(2, k, 1, n)"), "product(2, k, 1, n)", "2^(n)",
          "constant product");
    check(eval("product(k, k, 1, n)"), "product(k, k, 1, n)", "n!",
          "factorial product");

    // ---------------------------------------------------------------- matrices
    check(eval("det([[1,2],[3,4]])"), "det([[1,2],[3,4]])", "-2", "2x2 determinant");
    check(eval("det([[1,2,3,4],[5,6,7,8],[9,10,11,13],[2,0,1,3]])"),
          "det([[1,2,3,4],[5,6,7,8],[9,10,11,13],[2,0,1,3]])", "12",
          "4x4 determinant");
    check(eval("det([[x,1,0],[1,x,1],[0,1,x]])"),
          "det([[x,1,0],[1,x,1],[0,1,x]])", "x^3 - 2*x",
          "symbolic determinant");
    check(eval("inverse([[1,2],[3,4]])"), "inverse([[1,2],[3,4]])",
          "[[-2,1],[3/2,-1/2]]", "2x2 inverse");
    check(eval("rank([[1,2],[2,4]])"), "rank([[1,2],[2,4]])", "1", "matrix rank");
    // Mid-computation Rational products overflow int64 on this 5x5 even though
    // the determinant fits; the 128-bit Bareiss pass keeps it exact.
    check(eval("det([[123,456,789,321,654],[987,654,321,159,753],"
               "[135,792,468,246,579],[864,197,531,975,319],"
               "[258,369,147,852,741]])"),
          "det([[123,456,789,321,654],[987,654,321,159,753],"
          "[135,792,468,246,579],[864,197,531,975,319],"
          "[258,369,147,852,741]])",
          "228444694928703", "5x5 determinant with large entries");
    check(eval("det([[1,1/2,1/3,1/4],[1/2,1/3,1/4,1/5],"
               "[1/3,1/4,1/5,1/6],[1/4,1/5,1/6,1/7]])"),
          "det([[1,1/2,1/3,1/4],[1/2,1/3,1/4,1/5],"
          "[1/3,1/4,1/5,1/6],[1/4,1/5,1/6,1/7]])",
          "1/6048000", "Hilbert 4x4 determinant");
    check(eval("rank([[123,456,789,321,654],[987,654,321,159,753],"
               "[135,792,468,246,579],[864,197,531,975,319],"
               "[258,369,147,852,741]])"),
          "rank([[123,456,789,321,654],[987,654,321,159,753],"
          "[135,792,468,246,579],[864,197,531,975,319],"
          "[258,369,147,852,741]])",
          "5", "5x5 rank without intermediate overflow");

    // ------------------------------------------------- round-2 audit guards
    {
        // Negative integer power with a zero leading term must use the full
        // binomial expansion, not a truncated first-order formula.
        check(eval("limit((1/(1 + exp(-x)) - 1 + exp(-x))*exp(2*x), x, oo)"),
              "limit((1/(1 + exp(-x)) - 1 + exp(-x))*exp(2*x), x, oo)", "1",
              "series of a negative power with a zero leading term");
        check(eval("limit((1/(1 + exp(-x))^2 - 1 + 2*exp(-x))*exp(2*x), x, oo)"),
              "limit((1/(1 + exp(-x))^2 - 1 + 2*exp(-x))*exp(2*x), x, oo)", "3",
              "series of a squared negative power with a zero leading term");
    }
    {
        // An even root of a negative number is not real and must stay
        // symbolic instead of collapsing to 0.
        expect(field(eval("simplify(sqrt(-4))"), "result_expr") != "0",
               "sqrt(-4) does not simplify to zero");
        expect(field(eval("sqrt(-4)"), "result_expr").find("sqrt(-4)") !=
                   std::string::npos,
               "sqrt(-4) stays symbolic");
    }
    {
        Json r1 = eval("integral(1/x^2, x, -inf, inf)");
        expect(field(r1, "diagnostic_code") == "integral.divergent",
               "interior pole on an infinite range is divergent");
        Json r2 = eval("integral(1/(x - 1)^2, x, 0, inf)");
        expect(field(r2, "diagnostic_code") == "integral.divergent",
               "interior pole on a semi-infinite range is divergent");
        Json r3 = eval("integral(1/(x^2 + 1), x, -inf, inf)");
        expect(flag(r3, "closed_form"),
               "a pole-free denominator on the real line still converges");
    }
    check(eval("product(2, k, 5, 2)"), "product(2, k, 5, 2)", "1",
          "an empty product range is one");
    {
        Json r = eval("product(2, k, 1, n + 1)");
        expect(field(r, "diagnostic_code") == "exact.no_closed_form_product",
               "a compound symbolic bound is rejected rather than made a symbol");
    }
    check(eval("apart(1/sqrt(x))"), "apart(1/sqrt(x))", "1/sqrt(x)",
          "a negative fractional exponent is not treated as -1");
    {
        Json r1 = eval("solve(sin(2*x) = 1/2, x)");
        const std::string latex = field(r1, "result_latex");
        expect(latex.find("\\pi\\,k") != std::string::npos &&
                   latex.find("2\\pi\\,k") == std::string::npos,
               "sin(2x) = 1/2 uses the pi period, not 2*pi");
        Json r2 = eval("solve(sin(-2*x) = 1/2, x)");
        expect(field(r2, "result_latex").find("+ -") == std::string::npos,
               "a negative slope does not render a negative step");
    }
    check(eval("sin(pi^2/6)"), "sin(pi^2/6)", "sin(1/6*pi^2)",
          "pi^2 is not treated as a single factor of pi");

    // ------------------------------------------------- round-3 audit guards
    check(eval("integral(1/(x - 1/2)^2, x, 1, inf)"),
          "integral(1/(x - 1/2)^2, x, 1, inf)", "2",
          "a pole left of [1, inf) does not cause false divergence");
    check(eval("integral(1/(x + 1)^2, x, -inf, -2)"),
          "integral(1/(x + 1)^2, x, -inf, -2)", "1",
          "a pole right of (-inf, -2] does not cause false divergence");
    {
        Json r = eval("product(k^2, k, 1, n)");
        expect(!flag(r, "closed_form") &&
                   field(r, "diagnostic_code") == "exact.no_closed_form_product",
               "an unsupported symbolic product does not fall through to 1");
        Json r2 = eval("product(k, k, 2, n)");
        expect(!flag(r2, "closed_form") &&
                   field(r2, "diagnostic_code") == "exact.no_closed_form_product",
               "a symbolic product that is not n! does not return 1");
    }

    // ------------------------------------ final pre-integration contract
    check(eval("integral(ln(x), x, 1, 0)"), "integral(ln(x), x, 1, 0)", "1",
          "reversed bounds approach the endpoint from inside the interval");
    {
        Json r1 = eval("product(k, k, 1, 2*n)");
        expect(!flag(r1, "closed_form") &&
                   field(r1, "diagnostic_code") == "exact.no_closed_form_product",
               "product rejects a bound with trailing symbolic text");
        Json r2 = eval("sum(n, n=1, 2*k)");
        expect(!flag(r2, "closed_form") &&
                   field(r2, "diagnostic_code") == "exact.no_closed_form_sum",
               "sum rejects a bound with trailing symbolic text");
    }
    {
        const char* nul = calc_kernel_eval_json(nullptr);
        expect(nul != nullptr &&
                   std::string(nul).find("calc.bad_request") != std::string::npos,
               "the C ABI rejects a null request without crashing");
        if (nul) calc_kernel_free_string(nul);
        const char* empty = calc_kernel_eval_json("");
        expect(empty != nullptr &&
                   std::string(empty).find("calc.bad_request") != std::string::npos,
               "the C ABI rejects an empty request");
        if (empty) calc_kernel_free_string(empty);
    }
    {
        Json r = eval("integral(x^2, x)");
        const Json* actions = r.get("next_actions");
        expect(actions && actions->isArray() && !actions->array.empty(),
               "every result carries next_actions");
        const Json* steps = r.get("steps");
        expect(steps && steps->isArray() && !steps->array.empty() &&
                   steps->array[0].get("rule_id") != nullptr,
               "steps carry a locale-independent rule_id");
    }

    // ------------------------------------ follow-up remediation regressions
    {
        check(eval("lim((-ln(x))^2, x->inf)"), "lim((-ln(x))^2, x->inf)", "inf",
              "an even power of a negative leading term is positive");
        check(eval("lim((-ln(x))^3, x->inf)"), "lim((-ln(x))^3, x->inf)", "-inf",
              "an odd power of a negative leading term stays negative");
        check(eval("lim(sinh(x)/exp(x), x->inf)"), "lim(sinh(x)/exp(x), x->inf)",
              "1/2", "mrv rewrites sinh as exponentials");
        check(eval("lim(cosh(x)/exp(x), x->inf)"), "lim(cosh(x)/exp(x), x->inf)",
              "1/2", "mrv rewrites cosh as exponentials");
    }
    {
        Json r = eval("sin(x) + cos(x) = 5");
        expect(!flag(r, "closed_form") ||
                   field(r, "result_expr") == "\\varnothing",
               "a nonzero constant is not dropped from a trig equation");
    }
    {
        Json one = eval("x = sqrt(x + 2)");
        const auto roots = strings(one, "finite_solutions");
        expect(roots.size() == 1 && roots[0] == "2",
               "x = sqrt(x + 2) has the single real root 2");
        Json two = eval("2*sqrt(x + 1) = x + 1");
        const auto pair = strings(two, "finite_solutions");
        expect(pair.size() == 2 && pair[0] == "-1" && pair[1] == "3",
               "2*sqrt(x + 1) = x + 1 has roots -1 and 3");
        Json both = eval("sqrt(x) + sqrt(x + 1) = 3");
        const auto sum = strings(both, "finite_solutions");
        expect(flag(both, "closed_form") && sum.size() == 1 && sum[0] == "16/9",
               "two independent radicals solve exactly to 16/9");
        Json inconsistent = eval("sqrt(x^2 + 1) + sqrt(x^2 + 9) = 1");
        expect(flag(inconsistent, "closed_form") &&
                   field(inconsistent, "result_expr") == "\\varnothing",
               "a too-small radical sum has no real root");
    }
    {
        check(eval("1/sqrt(x) = 2"), "1/sqrt(x) = 2", "\\{\\frac{1}{4}\\}",
              "a reciprocal radical equation solves exactly");
        check(eval("2/sqrt(x) = 1"), "2/sqrt(x) = 1", "\\{4\\}",
              "a scaled reciprocal radical keeps its numeric factor");
        check(eval("1/sqrt(x - 1) = 2"), "1/sqrt(x - 1) = 2",
              "\\{\\frac{5}{4}\\}",
              "a reciprocal radical with an affine base shifts back");
        check(eval("1/sqrt(2*x + 1) = 3"), "1/sqrt(2*x + 1) = 3",
              "\\{-\\frac{4}{9}\\}",
              "an affine base with a leading coefficient inverts exactly");
        check(eval("1/sqrt(x) = x"), "1/sqrt(x) = x", "\\{1\\}",
              "a reciprocal radical equated to a power solves");
        check(eval("x*sqrt(x) = 8"), "x*sqrt(x) = 8", "\\{4\\}",
              "a half-integer power outside the denominator solves");
    }
    {
        Json none = eval("1/sqrt(x) = -2");
        expect(flag(none, "closed_form") &&
                   field(none, "result_expr") == "\\varnothing",
               "a negative reciprocal radical is rejected as extraneous");
    }
    {
        Json f = eval("factor(4*x^2 - 9*y^2)");
        Json back = eval("expand(" + field(f, "result_expr") + ")");
        Json want = eval("expand(4*x^2 - 9*y^2)");
        expect(field(back, "result_expr") == field(want, "result_expr"),
               "4x^2 - 9y^2 factors with its numeric coefficients");
        Json keep = eval("factor(2*x^2 - 5*y^2)");
        const std::string kept = field(keep, "result_expr");
        expect(kept.find("2*x^2") != std::string::npos &&
                   kept.find("5*y^2") != std::string::npos,
               "a nonsquare difference keeps its coefficients");
    }
    {
        const std::string deep = std::string(200, '[') + std::string(200, ']');
        const char* raw = calc_kernel_eval_json(deep.c_str());
        expect(raw != nullptr &&
                   std::string(raw).find("calc.bad_request") != std::string::npos,
               "deeply nested JSON is rejected without a stack overflow");
        if (raw) calc_kernel_free_string(raw);
    }
    {
        Json r = eval("x^2 - 2 = 0");
        expect(field(r, "variable") == "x", "the response names its variable");
        const auto tex = strings(r, "finite_solutions_latex");
        expect(tex.size() == 2 &&
                   (tex[0].find("\\sqrt{2}") != std::string::npos ||
                    tex[1].find("\\sqrt{2}") != std::string::npos),
               "roots carry their LaTeX form");
    }

    // ------------------------------------------------- doc 2 feature parity
    {
        check(eval("stirling1(5,2)"), "stirling1(5,2)", "-50",
              "signed Stirling number of the first kind");
        check(eval("derangement(5)"), "derangement(5)", "44",
              "derangement count");
        check(eval("euler_phi(36)"), "euler_phi(36)", "12", "Euler totient");
        check(eval("carmichael(36)"), "carmichael(36)", "6",
              "Carmichael lambda");
        check(eval("jacobi(5,11)"), "jacobi(5,11)", "1", "Jacobi symbol");
        check(eval("primitive_root(7)"), "primitive_root(7)", "3",
              "primitive root modulo a prime");
        check(eval("fib(20)"), "fib(20)", "6765", "Fibonacci number");
        check(eval("lucas(10)"), "lucas(10)", "123", "Lucas number");
        check(eval("berlekamp_massey(1,1,2,3,5,8)"),
              "berlekamp_massey(1,1,2,3,5,8)", "1, 1",
              "Berlekamp-Massey over the rationals");
        check(eval("graph_scc(4;0-1,1-2,2-0,2-3)"),
              "graph_scc(4;0-1,1-2,2-0,2-3)", "{0,1,2} | {3}",
              "strongly connected components");
        check(eval("graph_bridges(4;0-1,1-2,2-0,2-3)"),
              "graph_bridges(4;0-1,1-2,2-0,2-3)", "2-3", "bridges");
        check(eval("graph_bipartite(4;0-1,1-2,2-3,3-0)"),
              "graph_bipartite(4;0-1,1-2,2-3,3-0)", "true", "bipartite test");
        check(eval("graph_chromatic(4;0-1,1-2,2-3,3-0)"),
              "graph_chromatic(4;0-1,1-2,2-3,3-0)", "2", "chromatic number");
        check(eval("graph_bellman_ford(3;0-1:4,1-2:3,0-2:9;0)"),
              "graph_bellman_ford(3;0-1:4,1-2:3,0-2:9;0)",
              "0=0; 1=4; 2=7", "Bellman-Ford distances");
        check(eval("jacobian_det(x*y, x^2+y; x,y)"),
              "jacobian_det(x*y, x^2+y; x,y)", "y - 2*x^2",
              "Jacobian determinant");
        check(eval("mgf_pmf(0,1;1/2,1/2)"), "mgf_pmf(0,1;1/2,1/2)",
              "1/2*(exp(t) + 1)", "moment generating function from a PMF");
        Json relation = eval("relation_analyze(1,1;1,1)");
        expect(flag(relation, "closed_form") &&
                   field(relation, "result_expr").find("equivalence=true") !=
                       std::string::npos,
               "relation analysis identifies an equivalence relation");
    }
    {
        check(eval("det(1,2;3,4)"), "det(1,2;3,4)", "-2",
              "bare matrix rows parse");
        check(eval("det([[1,2],[3,4]])"), "det([[1,2],[3,4]])", "-2",
              "nested matrix rows parse");
        check(eval("trace([1,2;3,4])"), "trace([1,2;3,4])", "5",
              "matrix trace");
        check(eval("rref([1,2;3,4])"), "rref([1,2;3,4])", "[[1,0],[0,1]]",
              "reduced row echelon form");
        check(eval("matrix_add([[1,2],[3,4]], [[5,6],[7,8]])"),
              "matrix_add([[1,2],[3,4]], [[5,6],[7,8]])",
              "[[6,8],[10,12]]", "matrix addition");
        check(eval("matrix_subtract([[1,2],[3,4]], [[5,6],[7,8]])"),
              "matrix_subtract([[1,2],[3,4]], [[5,6],[7,8]])",
              "[[-4,-4],[-4,-4]]", "matrix subtraction");
        check(eval("matrix_scale([[1,2],[3,4]], 2)"),
              "matrix_scale([[1,2],[3,4]], 2)", "[[2,4],[6,8]]",
              "matrix scalar multiplication");
        check(eval("add_matrices([[1,2],[3,4]], [[5,6],[7,8]])"),
              "add_matrices([[1,2],[3,4]], [[5,6],[7,8]])",
              "[[6,8],[10,12]]", "matrix addition alias");
        check(eval("scale_matrix([[1,2],[3,4]], 2)"),
              "scale_matrix([[1,2],[3,4]], 2)", "[[2,4],[6,8]]",
              "matrix scaling alias");
        check(eval("solve_system([x+y=3, x-y=1],[x,y])"),
              "solve_system([x+y=3, x-y=1],[x,y])", "x=2, y=1",
              "linear system by exact elimination");
        Json eig = eval("eigenvalues([2,0;0,3])");
        const std::string values = field(eig, "result_expr");
        expect(flag(eig, "closed_form") &&
                   values.find('2') != std::string::npos &&
                   values.find('3') != std::string::npos,
               "eigenvalues come from the characteristic polynomial");
    }
    {
        Json tq = eval("t_quantile(0.975,10)", "auto", "explicit_numeric");
        expect(flag(tq, "numeric_only") && !flag(tq, "closed_form"),
               "quantiles are labelled numeric");
        const double q = std::stod(field(tq, "result_expr"));
        expect(std::fabs(q - 2.2281) < 1e-3, "t quantile matches the table");
        Json ec = eval("exp_cdf(2,0.5)", "auto", "explicit_numeric");
        const double e = std::stod(field(ec, "result_expr"));
        expect(std::fabs(e - (1.0 - std::exp(-1.0))) < 1e-6,
               "exponential CDF matches 1 - exp(-lambda x)");
        Json blocked = eval("t_quantile(0.975,10)");
        expect(field(blocked, "diagnostic_code") ==
                   "policy_violation.numeric_blocked_in_general_calc",
               "strict mode blocks a numeric-only quantile");
        Json evalf = eval("evalf(pi/4,10)", "auto", "explicit_numeric");
        expect(flag(evalf, "numeric_only") &&
                   field(evalf, "result_expr").rfind("0.785", 0) == 0,
               "evalf honours its digit argument");
    }
    {
        Json total = eval("sum(k^2,k,1,n)");
        expect(flag(total, "closed_form") &&
                   field(total, "result_expr").find('k') == std::string::npos,
               "a power sum is symbolic in n, not in k");
        check(eval("sum(1/(k*(k+1)),k,1,n)"), "sum(1/(k*(k+1)),k,1,n)",
              "n/(n + 1)", "telescoping sum");
        check(eval("taylor(sin(x),x,0,5)"), "taylor(sin(x),x,0,5)",
              "x - 1/6*x^3 + 1/120*x^5", "Taylor expansion");
        check(eval("subs(x^2+1,x=3)"), "subs(x^2+1,x=3)", "10",
              "symbolic substitution");
        check(eval("lim((x^6+x^5)/(x^6+1),x->inf)"),
              "lim((x^6+x^5)/(x^6+1),x->inf)", "1",
              "relative-order series keeps large leading exponents");
        Json trig = eval("solve(2sin(x)+3cos(x)=1,x)");
        expect(flag(trig, "closed_form") &&
                   field(trig, "result_expr").find("asin") != std::string::npos &&
                   field(trig, "result_expr").find("atan") != std::string::npos,
               "auxiliary-angle solution for a sin + b cos = c");
    }
    {
        const char* raw = calc_kernel_actions_json();
        std::string actions = raw ? raw : "";
        if (raw) calc_kernel_free_string(raw);
        expect(actions.find("\"stirling1\"") != std::string::npos &&
                   actions.find("\"solve_system\"") != std::string::npos &&
                   actions.find("\"eigenvalues\"") != std::string::npos,
               "the action registry exports the new actions");
    }

    // ------------------------------------------------------- strict policy guard
    {
        Json r = eval("x - cos(x) = 0");
        expect(!flag(r, "closed_form"), "transcendental equation has no closed form");
        expect(!flag(r, "numeric_only"), "strict mode never reports numeric output");
    }

    // ------------------------------------------------------- CK-001
    {
        Json r = eval("[[1,2];[3,4]]");
        expect(!flag(r, "ok") &&
                   field(r, "diagnostic_code") == "calc.bad_expression",
               "CK-001 a raw nested matrix is not a general expression");
        r = eval("[[1,2];[3,4]]", "det");
        check(r, "[[1,2];[3,4]] det", "-2",
              "CK-001 explicit det accepts semicolon rows");
        r = eval("[1,2],[3,4]", "det");
        check(r, "[1,2],[3,4] det", "-2",
              "CK-001 explicit det accepts comma-separated bracketed rows");
        r = eval("[[1,2],]", "det");
        expect(!flag(r, "ok") &&
                   field(r, "diagnostic_code") == "calc.bad_expression",
               "CK-001 trailing comma is rejected instead of silently ignored");
        r = eval("det([[1,2],])");
        expect(field(r, "diagnostic_code") == "calc.unsupported_form",
               "CK-001 malformed det argument is an unsupported form");
        r = eval("det([[1,2],[3,4]])");
        check(r, "det([[1,2],[3,4]])", "-2",
              "CK-001 nested matrix determinant still works");
        expect(hasRule(r, "matrix.det"),
               "CK-001 determinant records its proof step");
    }

    // ------------------------------------------------------- CK-002
    {
        Json r = eval("DET([[1,2],[3,4]])");
        expect(flag(r, "ok") && field(r, "action") == "det",
               "CK-002 action lookup is case-insensitive");
        check(r, "DET([[1,2],[3,4]])", "-2",
              "CK-002 upper-case determinant returns the value");
        r = eval("[[1,2];[3,4]]", "det");
        check(r, "[[1,2];[3,4]] det", "-2",
              "CK-002 requested action accepts a raw matrix argument");
        r = eval("[[1,2],[3,4]]", "matrix");
        check(r, "[[1,2],[3,4]] matrix", "[[1,2],[3,4]]",
              "CK-002 explicit matrix action returns the raw matrix");
        expect(flag(r, "closed_form") && hasRule(r, "matrix.result"),
               "CK-002 matrix action records its proof step");
        {
            const Json* ir = r.get("result_ir");
            expect(ir && field(*ir, "kind") == "list" &&
                       ir->get("args") && ir->get("args")->isArray() &&
                       ir->get("args")->array.size() == 2,
                   "CK-002 matrix result_ir keeps both rows");
        }
        r = eval("[[1,2],[3,4]]", "auto");
        expect(field(r, "diagnostic_code") == "calc.bad_expression",
               "CK-002 auto action refuses a raw matrix");
        r = eval("det([[1,2],[3,4]])", "inverse");
        expect(!flag(r, "closed_form") &&
                   field(r, "diagnostic_code") == "matrix.action_mismatch",
               "CK-002 call and requested action mismatch is reported");
        expect(field(r, "result_expr").empty(),
               "CK-002 an action mismatch emits no value");
    }

    // ------------------------------------------------------- CK-003
    {
        Json r = eval("solve_system([x <= 1],[x])");
        expect(!flag(r, "closed_form") &&
                   field(r, "diagnostic_code") ==
                       "matrix.nonlinear_or_inconsistent_system",
               "CK-003 an inequality is refused instead of solved as equality");
        r = eval("solve_system([x+y=1, x-y=1],[x,y])");
        check(r, "solve_system([x+y=1, x-y=1],[x,y])", "x=1, y=0",
              "CK-003 an ordinary linear system still solves");
        expect(hasRule(r, "matrix.solve_system"),
               "CK-003 linear system records its proof step");
        {
            const Json* ir = r.get("result_ir");
            expect(ir && field(*ir, "kind") == "list" &&
                       ir->get("args") && ir->get("args")->isArray() &&
                       ir->get("args")->array.size() == 2,
                   "CK-003 result_ir carries every solution component");
        }
    }

    // ------------------------------------------------------- CK-004
    {
        Json r = eval("eigenvalues([[1,2],[3,4]])");
        check(r, "eigenvalues([[1,2],[3,4]])",
              "{(-sqrt(33) + 5)/2,(sqrt(33) + 5)/2}",
              "CK-004 eigenvalues lists both radical roots");
        const Json* ir = r.get("result_ir");
        expect(ir && field(*ir, "kind") == "list" &&
                   ir->get("args") && ir->get("args")->isArray() &&
                   ir->get("args")->array.size() == 2,
               "CK-004 result_ir is the full two-element list");
        expect(hasRule(r, "matrix.eigenvalues"),
               "CK-004 eigenvalues records its proof step");
        r = eval("eigenvalues([[0,0,1],[1,0,0],[0,1,0]])");
        expect(!flag(r, "closed_form") &&
                   field(r, "diagnostic_code") ==
                       "matrix.eigenvalues_unavailable",
               "CK-004 complex 3x3 eigenvalues are reported, not dropped");
        r = eval("eigenvalues([[0,-1],[1,0]])");
        expect(field(r, "diagnostic_code") ==
                   "matrix.eigenvalues_unavailable",
               "CK-004 purely imaginary eigenvalues are reported, not dropped");
    }

    // ------------------------------------------------------- CK-005
    {
        const char* names[] = {
            "inverse",     "transpose",      "trace",          "eigenvalues",
            "multiply",    "product_matrix", "matrix_add",     "add_matrices",
            "matrix_subtract", "subtract_matrices", "matrix_scale",
            "scale_matrix", "matrix_scalar", "solve_system"};
        calc_kernel::SessionEnv env;
        for (const char* name : names) env.variables[name] = "99";
        for (const char* name : names) {
            const std::string expr = std::string(name) + "(x)";
            expect(calc_kernel::expandSessionEnv(expr, env) == expr,
                   std::string("CK-005 session variable does not shadow ") +
                       name);
        }
    }

    // ------------------------------------------------------- CK-006
    {
#if defined(__SIZEOF_INT128__)
        using calc_kernel::detail::Wide;
        const Wide minWide = -std::numeric_limits<Wide>::max() - 1;
        const unsigned __int128 magnitude =
            static_cast<unsigned __int128>(1) << 127;
        expect(calc_kernel::detail::absWide(minWide) == magnitude,
               "CK-006 absWide(INT128_MIN) does not overflow");
        expect(calc_kernel::detail::gcdWide(minWide, 0) == magnitude,
               "CK-006 gcdWide(INT128_MIN, 0) returns the unsigned magnitude");
        expect(calc_kernel::detail::gcdWide(-12, 8) == 4,
               "CK-006 gcdWide handles ordinary negative inputs");
#endif
        Json r = eval("solve(x^2 - 9223372036854775807 = 0, x)");
        expect(!flag(r, "closed_form") &&
                   field(r, "diagnostic_code") == "integer_overflow",
               "CK-006 OverflowError maps to integer_overflow");
        expect(hasRule(r, "integer_overflow"),
               "CK-006 overflow records its proof step");
    }

    // ------------------------------------------------------- CK-007
    {
        Json r = eval("det([a,0;0,1])", "auto", "strict_exact", "a");
        check(r, "det([a,0;0,1]) with x=a", "a",
              "CK-007 matrix cells parse with the requested variable");
        r = eval("det([x,0;0,1])", "auto", "strict_exact", "a");
        check(r, "det([x,0;0,1]) with x=a", "x",
              "CK-007 a non-variable symbol stays symbolic");
        r = eval("matrix_scale(1,2;3,4, 2)");
        check(r, "matrix_scale(1,2;3,4, 2)", "[[2,4],[6,8]]",
              "CK-007 matrix_scale accepts a comma before the scalar");
        expect(hasRule(r, "matrix.scale"),
               "CK-007 matrix_scale records its proof step");

        const calc_kernel::IRPtr rref = calc_kernel::irCall(
            "rref", {calc_kernel::irSymbol("A")});
        expect(calc_kernel::irToLatex(rref) ==
                   "\\operatorname{rref}\\left(A\\right)",
               "CK-007 rref LaTeX uses operatorname");
        const ode::Ex list = calc_kernel::detail::exprFromIR(
            calc_kernel::irList({calc_kernel::irNumber("1"),
                                 calc_kernel::irSymbol("x")}));
        expect(list && list->isFunc("List") && list->args.size() == 2,
               "CK-007 exprFromIR handles IRKind::List");

        r = eval("det([[1,2],[3,4]])");
        expect(hasRule(r, "matrix.det"), "CK-007 det records its step");
        r = eval("inverse([[1,2],[3,4]])");
        expect(hasRule(r, "matrix.inverse"),
               "CK-007 inverse records its step");
        r = eval("rank([[1,2],[3,4]])");
        expect(hasRule(r, "matrix.rank"), "CK-007 rank records its step");
        r = eval("transpose([[1,2],[3,4]])");
        expect(hasRule(r, "matrix.transpose"),
               "CK-007 transpose records its step");
        r = eval("multiply([[1,2],[3,4]], [[1,0],[0,1]])");
        expect(hasRule(r, "matrix.multiply"),
               "CK-007 multiply records its step");
    }

    // ------------------------------------------------ POLY-LA-001 (calc)
    {
        Json r = eval("factor(x^2 - 9223372036854775807)");
        check(r, "factor(x^2 - 9223372036854775807)",
              "x^2 - 9223372036854775807",
              "POLY-LA-001 INT64_MAX coefficient factors without UB");
        expect(flag(r, "closed_form") && hasRule(r, "poly.factor"),
               "POLY-LA-001 factor result is closed form");
        r = eval("factor(1/999999999999999999*x^2 + 1)");
        check(r, "factor(1/999999999999999999*x^2 + 1)",
              "1/999999999999999999*(x^2 + 999999999999999999)",
              "POLY-LA-001 rational leading coefficient is cleared");
        r = eval("factor(8999999999999999999*x + 1)");
        check(r, "factor(8999999999999999999*x + 1)",
              "8999999999999999999*(x + 1/8999999999999999999)",
              "POLY-LA-001 19-digit leading coefficient factors");
        r = eval("factor(x^2 - 9223372036854775808)");
        expect(!flag(r, "ok") &&
                   field(r, "diagnostic_code") == "calc.unsupported_form",
               "POLY-LA-001 INT64_MIN coefficient is refused cleanly");
    }


    // ------------------------------------------------ ADV-LA-001: calc_kernel
    // Advanced linear algebra actions, aliases, structured factor lists and
    // failure codes (phases 1-4 of the advanced linear algebra roadmap).
    {
        struct Case {
            const char* expression;
            const char* rule;
        };
        const Case cases[] = {
            {"hermitian_transpose([[1, i], [-i, 2]])",
             "matrix.hermitian_transpose"},
            {"conj_transpose([[1, 2], [3, 4]])",
             "matrix.hermitian_transpose"},
            {"complex_qr([[1, i], [0, 1]])", "matrix.complex_qr"},
            {"complex_cholesky([[2, i], [-i, 2]])",
             "matrix.complex_cholesky"},
            {"hermitian_eigen([[2, 1], [1, 2]])", "matrix.hermitian_eigen"},
            {"schur([[1, 2], [3, 4]])", "matrix.schur"},
            {"polar([[1, 2], [3, 4]])", "matrix.polar"},
            {"qz([[1, 2], [3, 4]], [[2, 0], [0, 1]])", "matrix.qz"},
            {"generalized_eigen([[1, 2], [3, 4]], [[2, 0], [0, 1]])",
             "matrix.generalized_eigen"},
            {"jordan([[1, 1], [0, 1]])", "matrix.jordan"},
            {"ldlt([[2, 1], [1, 2]])", "matrix.ldlt"},
            {"sparse_preconditioned_solve([[4, 1], [1, 3]], [1, 2])",
             "matrix.sparse_preconditioned_solve"},
            {"lanczos([[4, 1], [1, 3]])", "matrix.lanczos"},
            {"arnoldi([[1, 2], [3, 4]])", "matrix.arnoldi"},
            {"randomized_svd([[1, 2, 3], [4, 5, 6], [7, 8, 9]], 2)",
             "matrix.randomized_svd"},
            {"tikhonov([[1, 0], [0, 0.01]], [1, 1], 0.1)",
             "matrix.tikhonov"},
            {"tsvd([[1, 0], [0, 0.01], [0, 0]], [1, 1, 0], 0.001)",
             "matrix.tsvd"},
            {"sylvester([[1, 2], [0, 3]], [[-2, 1], [0, -4]], "
             "[[1, 0], [0, 1]])",
             "matrix.sylvester"},
            {"riccati([[-1, 1], [0, -2]], [[1, 0], [0, 1]], "
             "[[1, 0], [0, 1]], [[1, 0], [0, 1]])",
             "matrix.riccati"},
            {"matrix_sqrt([[4, 0], [0, 9]])", "matrix.matrix_sqrt"},
            {"matrix_log([[2, 0], [0, 3]])", "matrix.matrix_log"},
        };
        for (const auto& item : cases) {
            const bool exact =
                std::string(item.rule) == "matrix.hermitian_transpose";
            Json r = exact
                         ? eval(item.expression)
                         : eval(item.expression, "auto", "explicit_numeric");
            if (exact) {
                expect(flag(r, "ok") && flag(r, "closed_form") &&
                           !flag(r, "numeric_only") &&
                           hasRule(r, item.rule),
                       std::string("ADV-LA-001 exact action succeeds with step: ") +
                           item.expression);
            } else {
                expect(flag(r, "ok") && !flag(r, "closed_form") &&
                           flag(r, "numeric_only") &&
                           hasRule(r, item.rule),
                       std::string("ADV-LA-001 numeric action succeeds with step: ") +
                           item.expression);
            }
            expect(field(r, "diagnostic_code").empty(),
                   std::string("ADV-LA-001 action has no diagnostic: ") +
                       item.expression);
        }

        // Predicates answer booleans as symbolic true/false.
        Json herm = eval("is_hermitian([[2, i], [-i, 2]])");
        check(herm, "is_hermitian([[2, i], [-i, 2]])", "true",
              "ADV-LA-001 Hermitian predicate accepts a Hermitian matrix");
        Json notHerm = eval("is_hermitian([[1, 2], [3, 4]])");
        check(notHerm, "is_hermitian([[1, 2], [3, 4]])", "false",
              "ADV-LA-001 Hermitian predicate rejects a non-Hermitian matrix");
        Json unit = eval("is_unitary([[0, i], [i, 0]])");
        check(unit, "is_unitary([[0, i], [i, 0]])", "true",
              "ADV-LA-001 unitary predicate accepts a unitary matrix");
        Json notUnit = eval("is_unitary([[1, 2], [3, 4]])");
        check(notUnit, "is_unitary([[1, 2], [3, 4]])", "false",
              "ADV-LA-001 unitary predicate rejects a non-unitary matrix");
        expect(hasRule(herm, "matrix.is_hermitian") &&
                   hasRule(unit, "matrix.is_unitary"),
               "ADV-LA-001 predicate steps are recorded");

        // Explicit action with bare matrix rows is accepted for raw actions.
        Json bare = eval("1, i; -i, 2", "complex_cholesky", "explicit_numeric");
        check(bare, "1, i; -i, 2 | complex_cholesky", "[[1, 0]; [-i, 1]]",
              "ADV-LA-001 explicit bare complex matrix action parses");
        expect(hasRule(bare, "matrix.complex_cholesky"),
               "ADV-LA-001 explicit action records its step");

        // Structured factor IR: one list containing matrix lists, so LaTeX
        // renders factor matrices side by side rather than one large matrix.
        const char* factorExprs[] = {
            "complex_qr([[1, i], [0, 1]])",
            "hermitian_eigen([[2, 1], [1, 2]])",
            "schur([[1, 2], [3, 4]])",
            "polar([[1, 2], [3, 4]])",
            "qz([[1, 2], [3, 4]], [[2, 0], [0, 1]])",
            "generalized_eigen([[1, 2], [3, 4]], [[2, 0], [0, 1]])",
            "jordan([[1, 1], [0, 1]])",
            "ldlt([[2, 1], [1, 2]])",
            "lanczos([[4, 1], [1, 3]])",
            "randomized_svd([[1, 2, 3], [4, 5, 6], [7, 8, 9]], 2)",
        };
        for (const char* expression : factorExprs) {
            Json r = eval(expression, "auto", "explicit_numeric");
            const Json* ir = r.get("result_ir");
            const bool outerList =
                ir && field(*ir, "kind") == "list" && ir->get("args") &&
                ir->get("args")->isArray() && ir->get("args")->array.size() >= 2;
            bool everyFactorMatrixList = outerList;
            if (outerList) {
                for (const auto& factor : ir->get("args")->array) {
                    if (field(factor, "kind") != "list" ||
                        !factor.get("args") || !factor.get("args")->isArray()) {
                        everyFactorMatrixList = false;
                        break;
                    }
                    for (const auto& row : factor.get("args")->array) {
                        if (field(row, "kind") != "list") {
                            everyFactorMatrixList = false;
                            break;
                        }
                    }
                    if (!everyFactorMatrixList) break;
                }
            }
            expect(everyFactorMatrixList,
                   std::string("ADV-LA-001 factor IR is a list of matrices: ") +
                       expression);
        }

        // Structured factor LaTeX uses a tuple outside pmatrix.
        const calc_kernel::IRPtr factorIr = calc_kernel::irList(
            {calc_kernel::irList({calc_kernel::irList(
                 {calc_kernel::irNumber("1"), calc_kernel::irNumber("0")}),
              calc_kernel::irList({calc_kernel::irNumber("0"),
                                   calc_kernel::irNumber("1")})}),
             calc_kernel::irList({calc_kernel::irList(
                                      {calc_kernel::irNumber("2"),
                                       calc_kernel::irNumber("3")}),
                                  calc_kernel::irList(
                                      {calc_kernel::irNumber("4"),
                                       calc_kernel::irNumber("5")})})});
        const std::string factorTex = calc_kernel::irToLatex(factorIr);
        expect(factorTex.rfind("\\left(", 0) == 0 &&
                   factorTex.find("\\end{pmatrix},\\; \\begin{pmatrix}") !=
                       std::string::npos,
               "ADV-LA-001 structured factor list renders as a tuple");

        // Adjoint notation and negative imaginary units render cleanly.
        const calc_kernel::IRPtr adj = calc_kernel::irCall(
            "hermitian_transpose", {calc_kernel::irSymbol("A")});
        expect(calc_kernel::irToLatex(adj) == "A^{H}",
               "ADV-LA-001 adjoint call renders as A^{H}");
        const calc_kernel::IRPtr adjAlias = calc_kernel::irCall(
            "conj_transpose", {calc_kernel::irSymbol("A")});
        expect(calc_kernel::irToLatex(adjAlias) == "A^{H}",
               "ADV-LA-001 conj_transpose renders as A^{H}");
        Json ctrans = eval("hermitian_transpose([[1, i], [-i, 2]])");
        expect(field(ctrans, "result_latex").find("-1 \\cdot i") ==
                   std::string::npos,
               "ADV-LA-001 LaTeX does not print -1 \\cdot i");

        // Clean failures and domain rejections.
        struct Failure {
            const char* expression;
            const char* code;
        };
        const Failure failures[] = {
            {"complex_cholesky([[1, 2], [3, 4]])", "linalg_not_hermitian"},
            {"complex_cholesky([[1, 0], [0, -1]])",
             "linalg_not_positive_definite"},
            {"matrix_sqrt([[-1, 0], [0, 1]])",
             "linalg_matrix_sqrt_branch_cut"},
            {"matrix_log([[-1, 0], [0, 1]])",
             "linalg_matrix_log_branch_cut"},
            {"matrix_log([[0, 0], [0, 1]])", "linalg_matrix_log_domain"},
            {"ldlt([[1, 2], [3, 4]])", "linalg_not_symmetric"},
            {"tikhonov([[1, 0], [0, 1]], [1], 0.1)",
             "linalg_dimension_mismatch"},
            {"complex_qr([[1, 2], [3]])", "linalg_ragged_matrix"},
            {"sylvester([[1, 0], [0, 1]], [[-1, 0], [0, 1]], "
             "[[1, 0], [0, 1]])",
             "linalg_sylvester_singular"},
            {"jordan([[1, 2, 3], [4, 5, 6]])", "linalg_not_square"},
            {"lanczos([[1, 2, 3], [4, 5, 6]])", "linalg_not_square"},
        };
        for (const auto& item : failures) {
            const Json r = eval(item.expression, "auto", "explicit_numeric");
            const std::string got = field(r, "diagnostic_code");
            const bool ok = item.code[0] != '\0'
                                ? (!flag(r, "closed_form") && got == item.code)
                                : !flag(r, "closed_form");
            expect(ok,
                   std::string("ADV-LA-001 action fails cleanly: ") +
                       item.expression + " got=" + got);
        }
        Json badSqrt = eval("matrix_sqrt([[-1, 0], [0, 1]])", "auto",
                            "explicit_numeric");
        expect(field(badSqrt, "diagnostic_code") ==
                       "linalg_matrix_sqrt_branch_cut" &&
                   !flag(badSqrt, "closed_form"),
               "ADV-LA-001 matrix square root rejects the negative branch");
        Json badLog = eval("matrix_log([[-1, 0], [0, 1]])", "auto",
                           "explicit_numeric");
        expect(field(badLog, "diagnostic_code") ==
                       "linalg_matrix_log_branch_cut" &&
                   !flag(badLog, "closed_form"),
               "ADV-LA-001 matrix log rejects the negative real branch");
        Json badLdlt = eval("ldlt([[1, 2], [3, 4]])", "auto",
                            "explicit_numeric");
        expect(!flag(badLdlt, "closed_form") &&
                   field(badLdlt, "diagnostic_code") == "linalg_not_symmetric",
               "ADV-LA-001 LDLT rejects a non-symmetric matrix");

        // The parser does not treat these names as session variables and the
        // action registry resolves both canonical names and aliases.
        calc_kernel::SessionEnv env;
        const char* names[] = {
            "hermitian_transpose", "conj_transpose", "is_hermitian",
            "is_unitary", "complex_qr", "complex_cholesky", "hermitian_eigen",
            "schur", "polar", "qz", "generalized_eigen", "jordan", "ldlt",
            "sparse_preconditioned_solve", "lanczos", "arnoldi",
            "randomized_svd", "tikhonov", "tsvd", "sylvester", "riccati",
            "matrix_sqrt", "matrix_log"};
        for (const char* name : names) env.variables[name] = "99";
        for (const char* name : names) {
            const std::string expr = std::string(name) + "(x)";
            expect(calc_kernel::expandSessionEnv(expr, env) == expr,
                   std::string("ADV-LA-001 session variable does not shadow ") +
                       name);
        }
    }

    // ------------------------------------------------------ geometry workbenches
    {
        Json r = eval("geom_line_2d(a1=1,b1=-1,c1=0,a2=1,b2=1,c2=-2,x0=3,y0=0)");
        expect(flag(r, "ok") && flag(r, "closed_form") &&
                   !flag(r, "numeric_only") &&
                   field(r, "action") == "geom_line_2d",
               "GEO-001 an auto geometry call resolves its action");
        check(r, "geom_line_2d", "(1, 1)",
              "GEO-001 geometry result reaches the calculator");
        expect(hasRule(r, "step.title.geom_write_line_equations") &&
                   hasRule(r, "step.title.geom_angle_between_lines"),
               "GEO-001 geometry steps carry their proof rule ids");
        const Json* steps = r.get("steps");
        expect(steps && steps->isArray() && steps->array.size() == 7,
               "GEO-001 geometry line emits the full step table");
        expect(field(r, "diagnostic_code").empty(),
               "GEO-001 a solved geometry topic has no diagnostic");

        Json explicitCall = eval(
            "geom_line_2d(a1=1,b1=-1,c1=0,a2=1,b2=1,c2=-2,x0=3,y0=0)",
            "geom_line_2d");
        expect(flag(explicitCall, "ok") &&
                   field(explicitCall, "action") == "geom_line_2d" &&
                   field(explicitCall, "result_expr") == "(1, 1)",
               "GEO-001 an explicit geometry action runs the same topic");
        Json upper = eval(
            "GEOM_LINE_2D(a1=1,b1=-1,c1=0,a2=1,b2=1,c2=-2,x0=3,y0=0)");
        expect(flag(upper, "ok") &&
                   field(upper, "action") == "geom_line_2d",
               "GEO-001 geometry call names are case-insensitive");
        Json mismatch = eval("geom_line_2d(a1=1)", "det");
        expect(field(mismatch, "diagnostic_code") == "matrix.action_mismatch" &&
                   !flag(mismatch, "closed_form") &&
                   field(mismatch, "result_expr").empty(),
               "GEO-001 a geometry call with another requested action is refused");
    }
    {
        Json r = eval("geom_conic_classify(a=1,b=0,c=1,d=-2,e=0,f=0)");
        expect(flag(r, "ok") && flag(r, "closed_form") &&
                   !flag(r, "numeric_only"),
               "GEO-001 conic classification is exact");
        check(r, "geom_conic_classify(a=1,b=0,c=1,d=-2,e=0,f=0)",
              "type = circle", "GEO-001 conic type is returned");
        expect(hasRule(r, "step.title.geom_conic_canonical"),
               "GEO-001 conic classification keeps its steps");
    }
    {
        Json r = eval("geom_solids_3d(solid=sphere,r=2)");
        expect(flag(r, "ok") && flag(r, "closed_form"),
               "GEO-001 solid geometry stays symbolic");
        check(r, "geom_solids_3d(solid=sphere,r=2)",
              "sphere: volume = 32/3*pi", "GEO-001 sphere volume is exact");
        expect(hasRule(r, "step.title.geom_solid_volume") &&
                   hasRule(r, "step.title.geom_solid_formulas"),
               "GEO-001 solid geometry preserves its formula steps");
        Json bad = eval("geom_solids_3d(solid=nope)");
        expect(!flag(bad, "closed_form") &&
                   field(bad, "diagnostic_code") == "geom_unknown_solid" &&
                   field(bad, "result_expr").empty(),
               "GEO-001 a bad geometry parameter returns its diagnostic");
    }
    {
        Json r = eval("geom_surface_curvature()");
        expect(flag(r, "ok") && flag(r, "closed_form") &&
                   field(r, "result_expr") == "type = elliptic",
               "GEO-001 surface curvature uses the default unit sphere");
        expect(hasRule(r, "step.title.geom_surface_lines_of_curvature"),
               "GEO-001 surface curvature keeps its curvature-line step");
    }
    {
        Json bez = eval(
            "geom_bezier_spline(points=[[0,0],[1,2],[2,2],[3,0]],t=1/2)");
        expect(flag(bez, "ok") && !flag(bez, "closed_form") &&
                   !flag(bez, "numeric_only") &&
                   field(bez, "result_expr") == "B(1/2) = (3/2, 3/2)",
               "GEO-001 a bracket-list Bezier keeps exact point and approximate length");
        expect(hasRule(bez, "step.title.geom_bezier_bernstein"),
               "GEO-001 the Bezier call records its steps");

        Json vor = eval(
            "geom_voronoi_delaunay(points=[[0,0],[4,0],[4,4],[0,4],[2,2]])");
        expect(flag(vor, "ok") && flag(vor, "closed_form") &&
                   field(vor, "result_expr") == "triangles = 4, hull = 4",
               "GEO-001 a bracket-list Delaunay call triangulates the centre site");
        Json clip = eval(
            "geom_polygon_clip(subject=[[0,0],[4,0],[4,4],[0,4]],"
            "window=[[1,1],[3,1],[3,3],[1,3]])");
        expect(flag(clip, "ok") && flag(clip, "closed_form") &&
                   field(clip, "result_expr") == "area = 4",
               "GEO-001 a bracket-list clip call returns the clipped area");
        Json hull = eval(
            "geom_convex_hull(points=[[0,0],[4,0],[4,4],[0,4],[2,2]])");
        expect(flag(hull, "ok") && flag(hull, "closed_form") &&
                   field(hull, "result_expr") == "area = 16",
               "GEO-001 a bracket-list hull call returns the hull area");
        expect(hasRule(hull, "step.title.geom_hull_result"),
               "GEO-001 the hull call records its result step");
    }
    {
        Json parallel = eval(
            "geom_line_2d(a1=1,b1=-1,c1=0,a2=1,b2=-1,c2=1,x0=3,y0=0)");
        expect(!flag(parallel, "closed_form") &&
                   field(parallel, "diagnostic_code") == "geom_parallel_lines" &&
                   field(parallel, "result_expr").empty(),
               "GEO-001 parallel lines report geom_parallel_lines");
        expect(hasRule(parallel, "step.title.geom_compute_line_determinant"),
               "GEO-001 a rejected geometry result keeps prior proof steps");
        Json empty = eval("geom_bezier_spline(points=)");
        expect(!flag(empty, "closed_form") &&
                   field(empty, "diagnostic_code") == "geom_bad_data" &&
                   field(empty, "result_expr").empty(),
               "GEO-001 an explicit empty geometry list is rejected");
        Json malformed = eval("geom_line_2d(a1=1,b1)");
        expect(!flag(malformed, "closed_form") &&
                   field(malformed, "diagnostic_code") == "geom_bad_data",
               "GEO-001 a malformed key=value argument returns geom_bad_data");
    }
    {
        calc_kernel::SessionEnv env;
        for (const auto name : calc_kernel::detail::kGeometryActionNames)
            env.variables[std::string(name)] = "99";
        int protectedCount = 0;
        for (const auto name : calc_kernel::detail::kGeometryActionNames) {
            const std::string expr = std::string(name) + "(a=1)";
            if (calc_kernel::expandSessionEnv(expr, env) == expr)
                ++protectedCount;
        }
        expect(protectedCount == static_cast<int>(
                                    calc_kernel::detail::kGeometryActionNames.size()),
               "GEO-001 session variables do not shadow any geometry action");
        env.variables.clear();
        env.variables["a"] = "7";
        env.variables["b"] = "9";
        const std::string expr =
            "geom_conic_classify(a=1,b=0,c=1,d=2*a,e=b,f=-1)";
        expect(calc_kernel::expandSessionEnv(expr, env) ==
                   "geom_conic_classify(a=1,b=0,c=1,d=2*(7),e=(9),f=-1)",
               "GEO-001 session values expand but geometry keys stay intact");
    }

    // Core regression fixes: root multiplicity, trig/log identities and
    // long-decimal calculus coefficients.
    {
        Json r = eval("(x - 1)^3*(x + 2) = 0");
        expect(flag(r, "ok") && flag(r, "closed_form"),
               "polynomial equation with repeated roots is solved");
        const auto roots = strings(r, "finite_solutions");
        expect(roots.size() == 4 && roots[0] == "-2" && roots[1] == "1" &&
                   roots[2] == "1" && roots[3] == "1",
               "finite_solutions keeps root multiplicity");
        Json sq = eval("x^2 + 2*x + 1 = 0");
        const auto sqRoots = strings(sq, "finite_solutions");
        expect(sqRoots.size() == 2 && sqRoots[0] == "-1" && sqRoots[1] == "-1",
               "a double root is listed twice");
    }
    check(eval("cos(0.713 + 0.631) - (cos(0.713)*cos(0.631) - "
               "sin(0.713)*sin(0.631))",
               "simplify"),
          "cos(0.713 + 0.631) - cos(0.713)cos(0.631) + sin(0.713)sin(0.631)",
          "0", "cosine addition identity collapses to zero");
    check(eval("ln(1.774*0.994) - (ln(1.774) + ln(0.994))", "simplify"),
          "ln(1.774*0.994) - (ln(1.774) + ln(0.994))", "0",
          "log product identity collapses to zero");
    check(eval("ln(0.731^2) - 2*ln(0.731)", "simplify"),
          "ln(0.731^2) - 2*ln(0.731)", "0",
          "log power identity collapses to zero");
    check(eval("ln(1.783*1.107) - (ln(1.783) + ln(1.107))", "simplify"),
          "ln(1.783*1.107) - (ln(1.783) + ln(1.107))", "0",
          "another log product identity collapses to zero");
    check(eval("integrate(acos(x), x)"), "integrate(acos(x), x)",
          "-sqrt((-x^2 + 1)) + x*acos(x)", "integral of acos");
    {
        Json r = eval("integrate(asin(0.462210634058615*x), x)");
        expect(flag(r, "ok") && flag(r, "closed_form") &&
                   field(r, "result_expr").find("asin") != std::string::npos,
               "long-decimal asin integral stays exact and elementary");
        Json parts = eval("integrate(x*exp(0.839543643209811*x), x)");
        expect(flag(parts, "ok") && flag(parts, "closed_form"),
               "long-decimal integration by parts stays exact");
    }
    check(eval("diff(0.12345678901234567*x^2, x)"), "diff(long decimal*x^2)",
          "20/81*x", "long-decimal derivative compacts coefficients");
    check(eval("integrate(0.12345678901234567*x^2, x)"),
          "integrate(long decimal*x^2)", "10/243*x^3",
          "long-decimal integral compacts coefficients");

    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    if (failures) {
        std::cout << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All calc_kernel tests passed\n";
    return 0;
}
