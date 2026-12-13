// Infinit Lab — discrete mathematics, logic and graph workbench plugin.
// SPDX-License-Identifier: Apache-2.0
#include "plugins.hpp"

#include "infinit/discrete.hpp"
#include "infinit/probability.hpp"

#include "internal.hpp"
#include "plugin_util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace calc_kernel {
namespace {

using detail::Ex;
using infinit::discrete::Congruence;

std::string trimCopy(const std::string& text) { return detail::trim(text); }

std::vector<std::string> splitTopLevelBy(const std::string& text, char separator) {
    std::vector<std::string> out;
    int paren = 0, bracket = 0;
    std::string current;
    for (char c : text) {
        if (c == '(') ++paren;
        else if (c == ')') --paren;
        else if (c == '[') ++bracket;
        else if (c == ']') --bracket;
        if (c == separator && paren == 0 && bracket == 0) {
            out.push_back(trimCopy(current));
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    out.push_back(trimCopy(current));
    return out;
}

bool parseInt(const std::string& text, long long* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    try {
        std::size_t used = 0;
        const long long value = std::stoll(t, &used);
        if (used != t.size()) return false;
        *out = value;
        return true;
    } catch (...) {
        return false;
    }
}

// Exact decimal / scientific literal parser: "0.5" -> 1/2, "1e-3" -> 1/1000.
// Only values whose numerator and denominator fit in int64 are accepted.
bool parseDecimalRational(const std::string& text, ode::Rational* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    std::size_t i = 0;
    bool neg = false;
    if (t[i] == '+' || t[i] == '-') {
        neg = t[i] == '-';
        ++i;
    }
    std::string digits;
    int fractionDigits = 0;
    bool seenDot = false;
    for (; i < t.size(); ++i) {
        const char c = t[i];
        if (c == '.') {
            if (seenDot) return false;
            seenDot = true;
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            digits.push_back(c);
            if (seenDot) ++fractionDigits;
        } else {
            break;
        }
    }
    if (digits.empty()) return false;
    long long exponent = 0;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        ++i;
        bool expNeg = false;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
            expNeg = t[i] == '-';
            ++i;
        }
        if (i >= t.size()) return false;
        long long e = 0;
        for (; i < t.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(t[i]))) return false;
            e = e * 10 + (t[i] - '0');
            if (e > 400) return false;
        }
        exponent = expNeg ? -e : e;
    } else if (i != t.size()) {
        return false;
    }
    long long num = 0;
    for (char c : digits) {
        if (num > (std::numeric_limits<long long>::max() - 9) / 10) return false;
        num = num * 10 + (c - '0');
    }
    const long long scale = exponent - fractionDigits;
    long long den = 1;
    if (scale >= 0) {
        for (long long k = 0; k < scale; ++k) {
            if (num > std::numeric_limits<long long>::max() / 10) return false;
            num *= 10;
        }
    } else {
        for (long long k = 0; k < -scale; ++k) {
            if (den > std::numeric_limits<long long>::max() / 10) return false;
            den *= 10;
        }
    }
    *out = ode::Rational(neg ? -num : num, den);
    return true;
}

bool toSafeInt(long long v, int* out, int minValue = 0, int maxValue = 1000000) {
    if (!out) return false;
    if (v < minValue || v > maxValue) return false;
    *out = static_cast<int>(v);
    return true;
}

bool parseRational(const std::string& text, ode::Rational* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    const std::size_t slash = t.find('/');
    try {
        if (slash == std::string::npos) {
            return parseDecimalRational(t, out);
        }
        std::size_t used = 0;
        const long long num = std::stoll(t.substr(0, slash), &used);
        if (used != slash) return false;
        const std::string denominator = t.substr(slash + 1);
        const long long den = std::stoll(denominator, &used);
        if (used != denominator.size() || den == 0) return false;
        *out = ode::Rational(num, den);
        return true;
    } catch (...) {
        return false;
    }
}

// The body between the first '(' and the final ')', or the whole text.
std::string callBody(const std::string& expression) {
    const std::size_t open = expression.find('(');
    if (open == std::string::npos) return trimCopy(expression);
    if (expression.empty() || expression.back() != ')') return trimCopy(expression);
    return trimCopy(expression.substr(open + 1, expression.size() - open - 2));
}

std::vector<long long> parseIntList(const std::string& text) {
    std::vector<long long> values;
    for (const auto& part : splitTopLevelBy(text, ',')) {
        long long value = 0;
        if (!parseInt(part, &value)) return {};
        values.push_back(value);
    }
    return values;
}

std::vector<ode::Rational> parseRationalList(const std::string& text) {
    std::vector<ode::Rational> values;
    for (const auto& part : splitTopLevelBy(text, ',')) {
        ode::Rational value;
        if (!parseRational(part, &value)) return {};
        values.push_back(value);
    }
    return values;
}

bool parseDouble(const std::string& text, double* out) {
    if (!out) return false;
    const std::string t = trimCopy(text);
    if (t.empty()) return false;
    try {
        std::size_t used = 0;
        const double value = std::stod(t, &used);
        if (used != t.size() || !std::isfinite(value)) return false;
        *out = value;
        return true;
    } catch (...) {
        return false;
    }
}

std::vector<double> parseDoubleList(const std::string& text) {
    std::vector<double> values;
    for (const auto& part : splitTopLevelBy(text, ',')) {
        double value = 0.0;
        if (!parseDouble(part, &value)) return {};
        values.push_back(value);
    }
    return values;
}

// Twelve significant digits keeps a numeric result readable without pretending
// to more precision than a double carries.
std::string numberText(double value) {
    std::ostringstream out;
    out << std::setprecision(12) << value;
    return out.str();
}

struct EdgeText {
    int from{0};
    int to{0};
    long long weight{1};
};

bool parseEdge(const std::string& text, EdgeText* edge) {
    if (!edge) return false;
    const std::size_t colon = text.find(':');
    const std::string vertices = colon == std::string::npos
                                     ? text
                                     : text.substr(0, colon);
    const std::size_t dash = vertices.find('-', 1);
    if (dash == std::string::npos) return false;
    long long from = 0, to = 0;
    if (!parseInt(vertices.substr(0, dash), &from) ||
        !parseInt(vertices.substr(dash + 1), &to) || from < 0 || to < 0)
        return false;
    long long weight = 1;
    if (colon != std::string::npos && !parseInt(text.substr(colon + 1), &weight))
        return false;
    edge->from = static_cast<int>(from);
    edge->to = static_cast<int>(to);
    edge->weight = weight;
    return true;
}

bool parseEdgeList(const std::string& text, std::vector<EdgeText>* edges) {
    if (!edges) return false;
    edges->clear();
    const std::string t = trimCopy(text);
    if (t.empty()) return true;
    for (const auto& part : splitTopLevelBy(t, ',')) {
        EdgeText edge;
        if (!parseEdge(part, &edge)) return false;
        edges->push_back(edge);
    }
    return true;
}

std::string rationalText(const ode::Rational& value) {
    return ode::rationalToString(value);
}

std::string joinEdges(const std::vector<EdgeText>& edges) {
    std::string text;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        if (i) text += ",";
        text += std::to_string(edges[i].from) + "-" + std::to_string(edges[i].to);
        if (edges[i].weight != 1)
            text += ":" + std::to_string(edges[i].weight);
    }
    return text;
}

SolveOutcome plainOutcome(const SolveRequest& req, const std::string& expr,
                          const std::string& latex) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = true;
    out.numeric_only = false;
    out.result_expr = expr;
    out.result_latex = latex;
    out.result_ir = req.input_ir;
    return out;
}

SolveOutcome numericOutcome(const SolveRequest& req, const std::string& expr,
                           const std::string& latex) {
    SolveOutcome out;
    out.handled = true;
    out.closed_form = false;
    out.numeric_only = true;
    out.result_expr = expr;
    out.result_latex = latex;
    out.result_ir = req.input_ir;
    return out;
}

class DiscreteProbabilityPlugin final : public ISolverPlugin {
public:
    std::string name() const override { return "DiscreteProbabilityPlugin"; }
    int priority() const override { return 70; }

    bool can_handle(const SolveRequest& req) const override {
        static const char* actions[] = {
            "comb", "perm", "crt", "modinv", "stirling1", "stirling2", "bell", "catalan",
            "derangement", "euler_phi", "carmichael", "jacobi",
            "primitive_root", "fib", "lucas", "berlekamp_massey",
            "partition", "recurrence", "truth_table", "relation_analyze",
            "graph_shortest", "graph_mst", "graph_maxflow", "graph_trees",
            "graph_scc", "graph_bridges", "graph_bipartite", "graph_chromatic",
            "graph_bellman_ford",
            "bayes", "total_prob", "binom_pmf", "binom_cdf", "geom_pmf",
            "geom_cdf", "negbinom_pmf", "hypergeom_pmf", "poisson_pmf",
            "poisson_cdf", "norm_pdf", "norm_cdf", "norm_quantile",
            "gamma_cdf", "beta_cdf", "chi2_cdf", "t_cdf", "f_cdf",
            "exp_cdf", "weibull_cdf", "lognormal_cdf",
            "t_quantile", "chi2_quantile", "f_quantile", "gamma_quantile",
            "beta_quantile", "multireg", "jacobian_det", "mgf_pmf",
            "describe", "pearson", "spearman", "linreg", "ztest", "ttest1",
            "ttest2", "chisq_gof", "chisq_ind", "anova", "ci_mean", "markov",
            "markov_power", "mgf_binom", "moments"};
        for (const char* action : actions)
            if (req.requested_action == action) return true;
        return false;
    }

    SolveOutcome execute(const SolveRequest& req) const override {
        const std::string action = req.requested_action;
        const std::string body = callBody(req.expression);
        if (action == "comb") return binomial(req, body);
        if (action == "perm") return permutation(req, body);
        if (action == "stirling1") return stirlingFirst(req, body);
        if (action == "stirling2") return stirling2(req, body);
        if (action == "derangement") return derangement(req, body);
        if (action == "euler_phi") return eulerPhiAction(req, body);
        if (action == "carmichael") return carmichael(req, body);
        if (action == "jacobi") return jacobi(req, body);
        if (action == "primitive_root") return primitiveRootAction(req, body);
        if (action == "fib") return fibonacci(req, body);
        if (action == "lucas") return lucas(req, body);
        if (action == "berlekamp_massey") return berlekampMassey(req, body);
        if (action == "relation_analyze") return relation(req, body);
        if (action == "graph_scc") return stronglyConnected(req, body);
        if (action == "graph_bridges") return graphBridges(req, body);
        if (action == "graph_bipartite") return bipartite(req, body);
        if (action == "graph_chromatic") return chromatic(req, body);
        if (action == "graph_bellman_ford") return bellman(req, body);
        if (action == "bell") return bell(req, body);
        if (action == "catalan") return catalan(req, body);
        if (action == "partition") return partition(req, body);
        if (action == "crt") return crt(req, body);
        if (action == "modinv") return modInverse(req, body);
        if (action == "recurrence") return recurrence(req, body);
        if (action == "truth_table") return truthTable(req, body);
        if (action == "graph_shortest") return shortest(req, body);
        if (action == "graph_mst") return mst(req, body);
        if (action == "graph_maxflow") return maxflow(req, body);
        if (action == "graph_trees") return spanningTrees(req, body);
        if (action == "bayes") return bayes(req, body);
        if (action == "total_prob") return totalProbabilityAction(req, body);
        if (action == "binom_pmf") return binomialPmf(req, body);
        if (action == "binom_cdf") return binomialCdf(req, body);
        if (action == "geom_pmf") return geometricPmfAction(req, body);
        if (action == "geom_cdf") return geometricCdfAction(req, body);
        if (action == "negbinom_pmf") return negativeBinomial(req, body);
        if (action == "hypergeom_pmf") return hypergeometric(req, body);
        if (action == "poisson_pmf") return poissonPmf(req, body);
        if (action == "poisson_cdf") return poissonCdfAction(req, body);
        if (action == "norm_pdf") return normal(req, body, 0);
        if (action == "norm_cdf") return normal(req, body, 1);
        if (action == "norm_quantile") return normal(req, body, 2);
        if (action == "gamma_cdf") return gammaCdfAction(req, body);
        if (action == "beta_cdf") return betaCdfAction(req, body);
        if (action == "chi2_cdf") return chiSquareCdfAction(req, body);
        if (action == "t_cdf") return studentTCdfAction(req, body);
        if (action == "f_cdf") return fCdfAction(req, body);
        if (action == "exp_cdf") return exponentialCdfAction(req, body);
        if (action == "weibull_cdf") return weibullCdfAction(req, body);
        if (action == "lognormal_cdf") return lognormalCdfAction(req, body);
        if (action == "t_quantile") return quantileAction(req, body, "t");
        if (action == "chi2_quantile") return quantileAction(req, body, "chi2");
        if (action == "f_quantile") return quantileAction(req, body, "f");
        if (action == "gamma_quantile") return quantileAction(req, body, "gamma");
        if (action == "beta_quantile") return quantileAction(req, body, "beta");
        if (action == "multireg") return multipleRegressionAction(req, body);
        if (action == "jacobian_det") return jacobianDeterminantAction(req, body);
        if (action == "mgf_pmf") return mgfPmfAction(req, body);
        if (action == "describe") return describe(req, body);
        if (action == "pearson") return correlation(req, body, false);
        if (action == "spearman") return correlation(req, body, true);
        if (action == "linreg") return regression(req, body);
        if (action == "ztest") return zTestAction(req, body);
        if (action == "ttest1") return oneSampleT(req, body);
        if (action == "ttest2") return twoSampleT(req, body);
        if (action == "chisq_gof") return goodnessOfFit(req, body);
        if (action == "chisq_ind") return independence(req, body);
        if (action == "anova") return anova(req, body);
        if (action == "ci_mean") return confidence(req, body);
        if (action == "markov") return markov(req, body);
        if (action == "markov_power") return markovPowerAction(req, body);
        if (action == "mgf_binom") return binomialMgfAction(req, body);
        if (action == "moments") return moments(req, body);
        return {};
    }

private:
    SolveOutcome binomial(const SolveRequest& req, const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 2) return {};
        long long value = 0;
        if (!infinit::discrete::safeBinomial(args[0], args[1], &value))
            return overflow(req, "comb.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Combination",
                        "\\binom{" + std::to_string(args[0]) + "}{" +
                            std::to_string(args[1]) + "}=" +
                            std::to_string(value),
                        "comb.binomial");
        return out;
    }

    SolveOutcome permutation(const SolveRequest& req,
                             const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 2) return {};
        long long value = 0;
        if (!infinit::discrete::permutationCount(args[0], args[1], &value))
            return overflow(req, "perm.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Permutation",
                        "P(" + std::to_string(args[0]) + "," +
                            std::to_string(args[1]) + ")=" +
                            std::to_string(value),
                        "comb.permutation");
        return out;
    }

    SolveOutcome stirling2(const SolveRequest& req,
                           const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 2) return {};
        long long value = 0;
        if (!infinit::discrete::stirlingSecondKind(args[0], args[1], &value))
            return overflow(req, "stirling.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Stirling number of the second kind",
                        "S(" + std::to_string(args[0]) + "," +
                            std::to_string(args[1]) + ")=" +
                            std::to_string(value),
                        "comb.stirling_second");
        return out;
    }

    SolveOutcome stirlingFirst(const SolveRequest& req,
                               const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 2) return {};
        long long value = 0;
        if (!infinit::discrete::stirlingFirstKind(args[0], args[1], &value))
            return overflow(req, "stirling.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Stirling number of the first kind",
                        "s(" + std::to_string(args[0]) + "," +
                            std::to_string(args[1]) + ")=" +
                            std::to_string(value),
                        "comb.stirling_first");
        return out;
    }

    SolveOutcome derangement(const SolveRequest& req,
                             const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1) return {};
        long long value = 0;
        if (!infinit::discrete::derangementCount(args[0], &value))
            return overflow(req, "derangement.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Derangement count",
                        "!{}" + std::to_string(args[0]) + "=" +
                            std::to_string(value),
                        "comb.derangement");
        return out;
    }

    SolveOutcome eulerPhiAction(const SolveRequest& req,
                                const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1 || args[0] < 1) return {};
        long long value = 0;
        if (!infinit::discrete::eulerPhi(args[0], &value))
            return invalid(req, "number.invalid_argument");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Euler totient",
                        "\\varphi(" + std::to_string(args[0]) + ")=" +
                            std::to_string(value),
                        "number.euler_phi");
        return out;
    }

    SolveOutcome carmichael(const SolveRequest& req,
                            const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1 || args[0] < 1) return {};
        long long value = 0;
        if (!infinit::discrete::carmichaelLambda(args[0], &value))
            return invalid(req, "number.invalid_argument");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Carmichael function",
                        "\\lambda(" + std::to_string(args[0]) + ")=" +
                            std::to_string(value),
                        "number.carmichael");
        return out;
    }

    SolveOutcome jacobi(const SolveRequest& req,
                        const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 2 || args[1] <= 0 || args[1] % 2 == 0) return {};
        const int value = infinit::discrete::jacobiSymbol(args[0], args[1]);
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Jacobi symbol",
                        "\\left(\\frac{" + std::to_string(args[0]) + "}{" +
                            std::to_string(args[1]) + "}\\right)=" +
                            std::to_string(value),
                        "number.jacobi");
        return out;
    }

    SolveOutcome primitiveRootAction(const SolveRequest& req,
                                     const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1 || args[0] < 2) return {};
        long long value = 0;
        if (!infinit::discrete::primitiveRoot(args[0], &value))
            return invalid(req, "number.no_primitive_root");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Primitive root",
                        "g=" + std::to_string(value) +
                            " \\pmod{" + std::to_string(args[0]) + "}",
                        "number.primitive_root");
        return out;
    }

    SolveOutcome fibonacci(const SolveRequest& req,
                           const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1 || args[0] < 0) return {};
        long long value = 0;
        if (!infinit::discrete::fibonacciNumber(
                static_cast<unsigned long long>(args[0]), &value))
            return overflow(req, "fib.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Fibonacci number",
                        "F_{" + std::to_string(args[0]) + "}=" +
                            std::to_string(value),
                        "comb.fibonacci");
        return out;
    }

    SolveOutcome lucas(const SolveRequest& req, const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1 || args[0] < 0) return {};
        long long value = 0;
        if (!infinit::discrete::lucasNumber(
                static_cast<unsigned long long>(args[0]), &value))
            return overflow(req, "lucas.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Lucas number",
                        "L_{" + std::to_string(args[0]) + "}=" +
                            std::to_string(value),
                        "comb.lucas");
        return out;
    }

    SolveOutcome berlekampMassey(const SolveRequest& req,
                                 const std::string& body) const {
        const auto values = parseRationalList(body);
        if (values.size() < 2) return {};
        const auto recurrence = infinit::discrete::berlekampMasseyRational(values);
        if (recurrence.empty()) return invalid(req, "sequence.degenerate");
        std::string plainText, tex;
        for (std::size_t i = 0; i < recurrence.size(); ++i) {
            if (i) { plainText += ", "; tex += ",\\ "; }
            plainText += rationalText(recurrence[i]);
            tex += rationalText(recurrence[i]);
        }
        auto out = plainOutcome(req, plainText, tex);
        detail::addStep(out, "Berlekamp-Massey recurrence", tex,
                        "sequence.berlekamp_massey");
        return out;
    }

    SolveOutcome relation(const SolveRequest& req,
                          const std::string& body) const {
        std::vector<std::vector<int>> matrix;
        for (const auto& row : splitTopLevelBy(body, ';')) {
            std::vector<int> values;
            for (const auto& part : splitTopLevelBy(row, ',')) {
                long long value = 0;
                if (!parseInt(part, &value) || (value != 0 && value != 1))
                    return invalid(req, "relation.invalid_matrix");
                values.push_back(static_cast<int>(value));
            }
            if (values.empty()) return invalid(req, "relation.invalid_matrix");
            matrix.push_back(std::move(values));
        }
        infinit::discrete::RelationAnalysis analysis;
        if (!infinit::discrete::analyzeRelation(matrix, &analysis))
            return invalid(req, "relation.invalid_matrix");
        std::string plainText = "reflexive=";
        plainText += analysis.reflexive ? "true" : "false";
        plainText += "; symmetric=";
        plainText += analysis.symmetric ? "true" : "false";
        plainText += "; transitive=";
        plainText += analysis.transitive ? "true" : "false";
        plainText += "; equivalence=";
        plainText += analysis.equivalence ? "true" : "false";
        plainText += "; partial order=";
        plainText += analysis.partialOrder ? "true" : "false";
        plainText += "; lattice=";
        plainText += analysis.lattice ? "true" : "false";
        auto out = plainOutcome(req, plainText, plainText);
        detail::addStep(out, "Relation analysis", plainText,
                        "relation.analyze");
        return out;
    }

    SolveOutcome bell(const SolveRequest& req, const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1) return {};
        long long value = 0;
        if (!infinit::discrete::bellNumber(args[0], &value))
            return overflow(req, "bell.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Bell number",
                        "B_{" + std::to_string(args[0]) + "}=" +
                            std::to_string(value),
                        "comb.bell");
        return out;
    }

    SolveOutcome catalan(const SolveRequest& req,
                         const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1) return {};
        long long value = 0;
        if (!infinit::discrete::catalanNumber(args[0], &value))
            return overflow(req, "catalan.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Catalan number",
                        "C_{" + std::to_string(args[0]) + "}=" +
                            std::to_string(value),
                        "comb.catalan");
        return out;
    }

    SolveOutcome partition(const SolveRequest& req,
                           const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 1) return {};
        long long value = 0;
        if (!infinit::discrete::partitionNumber(args[0], &value))
            return overflow(req, "partition.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Integer partition",
                        "p(" + std::to_string(args[0]) + ")=" +
                            std::to_string(value),
                        "comb.euler_pentagonal");
        return out;
    }

    SolveOutcome crt(const SolveRequest& req, const std::string& body) const {
        std::vector<Congruence> equations;
        for (const auto& part : splitTopLevelBy(body, ';')) {
            const auto values = parseIntList(part);
            if (values.size() != 2) return {};
            equations.push_back({values[0], values[1]});
        }
        if (equations.size() < 2) return {};
        Congruence result;
        if (!infinit::discrete::solveGeneralCRT(equations, &result)) {
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = false;
            out.result_ir = req.input_ir;
            out.result_expr = "inconsistent";
            out.result_latex = "\\text{inconsistent}";
            out.diagnostic_code = "number.crt_inconsistent";
            return out;
        }
        auto out = detail::outcomeFor(req, ode::Num(result.rem));
        detail::addStep(out, "General CRT",
                        "x\\equiv " + std::to_string(result.rem) +
                            "\\pmod{" + std::to_string(result.mod) + "}",
                        "number.general_crt");
        return out;
    }

    SolveOutcome modInverse(const SolveRequest& req,
                            const std::string& body) const {
        const auto args = parseIntList(body);
        if (args.size() != 2) return {};
        long long value = 0;
        if (!infinit::discrete::modInverse(args[0], args[1], &value)) {
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = false;
            out.result_ir = req.input_ir;
            out.result_expr = "no inverse";
            out.result_latex = "\\text{no inverse}";
            out.diagnostic_code = "number.no_inverse";
            return out;
        }
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Modular inverse",
                        std::to_string(args[0]) + "^{-1}\\equiv " +
                            std::to_string(value) + "\\pmod{" +
                            std::to_string(args[1]) + "}",
                        "number.mod_inverse");
        return out;
    }

    SolveOutcome recurrence(const SolveRequest& req,
                            const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 3) return {};
        const auto coefficients = parseRationalList(fields[0]);
        const auto initial = parseRationalList(fields[1]);
        long long n = 0;
        if (coefficients.empty() || !parseInt(fields[2], &n) || n < 0 ||
            initial.size() != coefficients.size())
            return {};
        ode::Rational value;
        if (!infinit::discrete::linearRecurrenceNth(
                coefficients, initial, static_cast<unsigned long long>(n), &value))
            return overflow(req, "recurrence.overflow");
        auto out = detail::outcomeFor(req, ode::Num(value));
        auto closed = infinit::discrete::solveLinearRecurrence(coefficients,
                                                               initial);
        if (closed.ok)
            detail::addStep(out, "Closed form", closed.latex,
                            "recurrence.closed_form",
                            closed.plain);
        detail::addStep(out, "Direct recurrence evaluation",
                        "a_{" + std::to_string(n) + "}=" + rationalText(value),
                        "recurrence.exact_index");
        return out;
    }

    SolveOutcome truthTable(const SolveRequest& req,
                            const std::string& body) const {
        infinit::discrete::TruthTable table;
        std::string error;
        if (!infinit::discrete::truthTable(body, &table, &error)) {
            SolveOutcome out;
            out.handled = true;
            out.closed_form = false;
            out.numeric_only = false;
            out.result_ir = req.input_ir;
            out.result_expr = error;
            // \text{...} needs LaTeX specials escaped, including a bare '&'
            // that would otherwise be read as an array separator.
            std::string escaped;
            for (char c : error) {
                if (c == '&' || c == '%' || c == '#' || c == '_' || c == '$')
                    escaped.push_back('\\');
                escaped.push_back(c);
            }
            out.result_latex = "\\text{" + escaped + "}";
            out.diagnostic_code = "logic.invalid_formula";
            return out;
        }
        const std::string dnf = infinit::discrete::canonicalDnf(table);
        const std::string cnf = infinit::discrete::canonicalCnf(table);
        const std::string sop = infinit::discrete::minimalSop(table);
        const std::string summary =
            std::string("tautology=") + (table.tautology ? "true" : "false") +
            "; satisfiable=" + (table.satisfiable ? "true" : "false") +
            "; minimal=" + (sop.empty() ? "unsupported" : sop);
        auto out = plainOutcome(req, summary,
                                "\\text{" +
                                    std::string(table.tautology ? "tautology"
                                                                : "not a tautology") +
                                    "}");
        std::string tableText;
        std::string tableLatex = "\\begin{array}{" +
                                 std::string(table.variables.size(), 'c') +
                                 "|c}";
        for (const auto& variable : table.variables)
            tableLatex += variable + " & ";
        tableLatex += "f\\\\\\hline ";
        for (std::size_t row = 0; row < table.outputs.size(); ++row) {
            for (std::size_t v = 0; v < table.variables.size(); ++v) {
                const std::string cell =
                    std::to_string(table.assignments[row][v]);
                tableText += cell + " ";
                tableLatex += cell + " & ";
            }
            tableText += "| " + std::to_string(table.outputs[row]) + "\n";
            tableLatex += std::to_string(table.outputs[row]);
            if (row + 1 < table.outputs.size()) tableLatex += "\\\\ ";
        }
        tableLatex += "\\end{array}";
        detail::addStep(out, "Truth table", tableLatex, "logic.truth_table",
                        tableText);
        detail::addStep(out, "Canonical DNF", dnf, "logic.canonical_dnf");
        detail::addStep(out, "Canonical CNF", cnf, "logic.canonical_cnf");
        if (!sop.empty())
            detail::addStep(out, "Minimal sum of products", sop,
                            "logic.quine_mccluskey");
        return out;
    }

    SolveOutcome shortest(const SolveRequest& req,
                          const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 4) return {};
        long long n = 0, source = 0, target = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges) ||
            !parseInt(fields[2], &source) || !parseInt(fields[3], &target) ||
            source < 0 || source >= n || target < 0 || target >= n)
            return {};
        std::vector<infinit::discrete::WeightedEdge> edges;
        for (const auto& edge : textEdges)
            edges.push_back({edge.from, edge.to, edge.weight});
        std::vector<long long> distance;
        std::vector<int> parent;
        if (!infinit::discrete::dijkstra(static_cast<int>(n), edges,
                                         static_cast<int>(source), &distance,
                                         &parent))
            return {};
        if (distance[static_cast<std::size_t>(target)] ==
            std::numeric_limits<long long>::max()) {
            auto out = plainOutcome(req, "unreachable", "\\infty");
            out.closed_form = true;
            return out;
        }
        std::vector<int> path;
        for (int v = static_cast<int>(target); v >= 0;
             v = parent[static_cast<std::size_t>(v)]) {
            path.push_back(v);
            if (v == source) break;
        }
        std::reverse(path.begin(), path.end());
        std::string pathText;
        for (std::size_t i = 0; i < path.size(); ++i) {
            if (i) pathText += "->";
            pathText += std::to_string(path[i]);
        }
        const std::string result =
            "distance=" + std::to_string(distance[static_cast<std::size_t>(target)]) +
            "; path=" + pathText;
        auto out = plainOutcome(req, result, result);
        detail::addStep(out, "Shortest path", pathText, "graph.dijkstra");
        return out;
    }

    SolveOutcome mst(const SolveRequest& req, const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        long long n = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges))
            return {};
        std::vector<infinit::discrete::WeightedEdge> edges;
        for (const auto& edge : textEdges)
            edges.push_back({edge.from, edge.to, edge.weight});
        std::vector<infinit::discrete::WeightedEdge> tree;
        long long total = 0;
        if (!infinit::discrete::kruskal(static_cast<int>(n), edges, &tree,
                                        &total))
            return {};
        std::vector<EdgeText> treeText;
        for (const auto& edge : tree)
            treeText.push_back({edge.from, edge.to, edge.weight});
        const std::string result =
            "weight=" + std::to_string(total) + "; edges=" + joinEdges(treeText);
        auto out = plainOutcome(req, result, result);
        detail::addStep(out, "Minimum spanning tree", joinEdges(treeText),
                        "graph.kruskal");
        return out;
    }

    SolveOutcome maxflow(const SolveRequest& req,
                         const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 4) return {};
        long long n = 0, source = 0, sink = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges) ||
            !parseInt(fields[2], &source) || !parseInt(fields[3], &sink) ||
            source < 0 || source >= n || sink < 0 || sink >= n)
            return {};
        std::vector<infinit::discrete::FlowEdge> edges;
        for (const auto& edge : textEdges)
            edges.push_back({edge.from, edge.to, edge.weight, 0});
        long long flow = 0;
        if (!infinit::discrete::edmondsKarp(static_cast<int>(n), &edges,
                                           static_cast<int>(source),
                                           static_cast<int>(sink), &flow))
            return {};
        auto out = detail::outcomeFor(req, ode::Num(flow));
        detail::addStep(out, "Maximum flow", "f_{\\max}=" +
                            std::to_string(flow), "graph.edmonds_karp");
        return out;
    }

    SolveOutcome spanningTrees(const SolveRequest& req,
                               const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        long long n = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges))
            return {};
        // Kirchhoff builds an n x n exact matrix; refuse sizes that would
        // allocate or iterate for an unbounded amount of time.
        constexpr long long kMaxKirchhoffNodes = 64;
        if (n > kMaxKirchhoffNodes) return overflow(req, "exact.limit_exceeded");
        std::vector<std::vector<long long>> adjacency(
            static_cast<std::size_t>(n), std::vector<long long>(static_cast<std::size_t>(n), 0));
        for (const auto& edge : textEdges) {
            if (edge.from < 0 || edge.from >= n || edge.to < 0 || edge.to >= n)
                return {};
            adjacency[static_cast<std::size_t>(edge.from)][static_cast<std::size_t>(edge.to)] +=
                edge.weight;
            adjacency[static_cast<std::size_t>(edge.to)][static_cast<std::size_t>(edge.from)] +=
                edge.weight;
        }
        long long trees = 0;
        if (!infinit::discrete::kirchhoffSpanningTrees(static_cast<int>(n),
                                                       adjacency, &trees))
            return overflow(req, "graph.tree_overflow");
        auto out = detail::outcomeFor(req, ode::Num(trees));
        detail::addStep(out, "Kirchhoff matrix-tree theorem",
                        "\\tau(G)=" + std::to_string(trees),
                        "graph.kirchhoff");
        return out;
    }

    SolveOutcome stronglyConnected(const SolveRequest& req,
                                   const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        long long n = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges))
            return {};
        std::vector<std::pair<int, int>> edges;
        for (const auto& edge : textEdges)
            edges.emplace_back(edge.from, edge.to);
        const auto components =
            infinit::discrete::stronglyConnectedComponents(static_cast<int>(n), edges);
        std::string plainText;
        for (std::size_t i = 0; i < components.size(); ++i) {
            if (i) plainText += " | ";
            plainText += "{";
            for (std::size_t j = 0; j < components[i].size(); ++j) {
                if (j) plainText += ",";
                plainText += std::to_string(components[i][j]);
            }
            plainText += "}";
        }
        auto out = plainOutcome(req, plainText, plainText);
        detail::addStep(out, "Strongly connected components", plainText,
                        "graph.scc");
        return out;
    }

    SolveOutcome graphBridges(const SolveRequest& req,
                              const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        long long n = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges))
            return {};
        std::vector<std::pair<int, int>> edges;
        for (const auto& edge : textEdges)
            edges.emplace_back(edge.from, edge.to);
        const auto found = infinit::discrete::bridges(static_cast<int>(n), edges);
        std::vector<EdgeText> text;
        for (const auto& edge : found) text.push_back({edge.first, edge.second, 1});
        const std::string plainText = joinEdges(text);
        auto out = plainOutcome(req, plainText.empty() ? "none" : plainText,
                                plainText.empty() ? "\\varnothing" : plainText);
        detail::addStep(out, "Bridges", plainText.empty() ? "none" : plainText,
                        "graph.bridges");
        return out;
    }

    SolveOutcome bipartite(const SolveRequest& req,
                           const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        long long n = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges))
            return {};
        std::vector<std::pair<int, int>> edges;
        for (const auto& edge : textEdges)
            edges.emplace_back(edge.from, edge.to);
        bool result = false;
        if (!infinit::discrete::isBipartite(static_cast<int>(n), edges, &result))
            return invalid(req, "graph.invalid_input");
        auto out = plainOutcome(req, result ? "true" : "false",
                                result ? "\\text{true}" : "\\text{false}");
        detail::addStep(out, "Bipartite test",
                        result ? "\\text{bipartite}" : "\\text{not bipartite}",
                        "graph.bipartite");
        return out;
    }

    SolveOutcome chromatic(const SolveRequest& req,
                           const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        long long n = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges))
            return {};
        std::vector<std::pair<int, int>> edges;
        for (const auto& edge : textEdges)
            edges.emplace_back(edge.from, edge.to);
        const int value = infinit::discrete::chromaticNumberSmall(
            static_cast<int>(n), edges);
        if (value < 0) return overflow(req, "graph.chromatic_limit");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Chromatic number",
                        "\\chi(G)=" + std::to_string(value),
                        "graph.chromatic");
        return out;
    }

    SolveOutcome bellman(const SolveRequest& req,
                         const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 3) return {};
        long long n = 0, source = 0;
        std::vector<EdgeText> textEdges;
        if (!parseInt(fields[0], &n) || n <= 0 ||
            !parseEdgeList(fields[1], &textEdges) ||
            !parseInt(fields[2], &source) || source < 0 || source >= n)
            return {};
        std::vector<infinit::discrete::WeightedEdge> edges;
        for (const auto& edge : textEdges)
            edges.push_back({edge.from, edge.to, edge.weight});
        std::vector<long long> distance;
        std::vector<int> parent;
        bool negative = false;
        if (!infinit::discrete::bellmanFord(static_cast<int>(n), edges,
                                            static_cast<int>(source), &distance,
                                            &parent, &negative))
            return invalid(req, "graph.invalid_input");
        if (negative) {
            auto out = invalid(req, "graph.negative_cycle");
            out.result_expr = "negative cycle";
            out.result_latex = "\\text{negative cycle}";
            return out;
        }
        std::string plainText;
        for (long long v = 0; v < n; ++v) {
            if (v) plainText += "; ";
            plainText += std::to_string(v) + "=";
            plainText += distance[static_cast<std::size_t>(v)] ==
                                 std::numeric_limits<long long>::max()
                             ? "inf"
                             : std::to_string(distance[static_cast<std::size_t>(v)]);
        }
        auto out = plainOutcome(req, plainText, plainText);
        detail::addStep(out, "Bellman-Ford", plainText, "graph.bellman_ford");
        return out;
    }

    // ------------------------------------------------------------ probability

    SolveOutcome bayes(const SolveRequest& req, const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto priors = parseRationalList(fields[0]);
        const auto likelihoods = parseRationalList(fields[1]);
        if (priors.empty() || priors.size() != likelihoods.size()) return {};
        std::vector<ode::Rational> posterior;
        if (!infinit::probability::bayesPosterior(priors, likelihoods, &posterior))
            return invalid(req, "prob.invalid_bayes");
        auto out = plainOutcome(req, "", "");
        std::string list, latex;
        for (std::size_t i = 0; i < posterior.size(); ++i) {
            if (i) { list += ","; latex += ", "; }
            list += rationalText(posterior[i]);
            latex += rationalText(posterior[i]);
        }
        out.result_expr = "posterior=[" + list + "]";
        out.result_latex = "P(H_i\\mid E)=\\left(" + latex + "\\right)";
        detail::addStep(out, "Bayes' theorem",
                        out.result_latex, "prob.bayes");
        return out;
    }

    SolveOutcome totalProbabilityAction(const SolveRequest& req,
                                        const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto priors = parseRationalList(fields[0]);
        const auto conditionals = parseRationalList(fields[1]);
        if (priors.empty() || priors.size() != conditionals.size()) return {};
        ode::Rational value;
        if (!infinit::probability::totalProbability(priors, conditionals, &value))
            return invalid(req, "prob.invalid_total_probability");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Law of total probability",
                        "P(B)=\\sum_i P(A_i)P(B\\mid A_i)=" + rationalText(value),
                        "prob.total_probability");
        return out;
    }

    SolveOutcome binomialPmf(const SolveRequest& req,
                             const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 3) return {};
        long long n = 0, k = 0;
        ode::Rational p;
        if (!parseInt(fields[0], &n) || !parseInt(fields[1], &k) ||
            !parseRational(fields[2], &p) || n < 0 || k < 0 || k > n)
            return {};
        ode::Rational value;
        if (!infinit::probability::binomialPmf(static_cast<int>(n),
                                               static_cast<int>(k), p, &value))
            return invalid(req, "prob.invalid_binomial");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Binomial PMF",
                        "P(X=" + std::to_string(k) + ")=\\binom{" +
                            std::to_string(n) + "}{" + std::to_string(k) + "}p^k(1-p)^{n-k}=" +
                            rationalText(value),
                        "prob.binomial_pmf");
        return out;
    }

    SolveOutcome binomialCdf(const SolveRequest& req,
                             const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 3) return {};
        long long n = 0, k = 0;
        ode::Rational p;
        if (!parseInt(fields[0], &n) || !parseInt(fields[1], &k) ||
            !parseRational(fields[2], &p) || n < 0)
            return {};
        ode::Rational value;
        if (!infinit::probability::binomialCdf(static_cast<int>(n),
                                               static_cast<int>(k), p, &value))
            return invalid(req, "prob.invalid_binomial");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Binomial CDF",
                        "P(X\\le " + std::to_string(k) + ")=" + rationalText(value),
                        "prob.binomial_cdf");
        return out;
    }

    SolveOutcome geometricPmfAction(const SolveRequest& req,
                                    const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 2) return {};
        long long k = 0;
        ode::Rational p;
        if (!parseInt(fields[0], &k) || !parseRational(fields[1], &p)) return {};
        ode::Rational value;
        if (!infinit::probability::geometricPmf(static_cast<int>(k), p, &value))
            return invalid(req, "prob.invalid_geometric");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Geometric PMF",
                        "P(X=" + std::to_string(k) + ")=(1-p)^{k-1}p=" +
                            rationalText(value),
                        "prob.geometric_pmf");
        return out;
    }

    SolveOutcome geometricCdfAction(const SolveRequest& req,
                                    const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 2) return {};
        long long k = 0;
        ode::Rational p;
        if (!parseInt(fields[0], &k) || !parseRational(fields[1], &p)) return {};
        ode::Rational value;
        if (!infinit::probability::geometricCdf(static_cast<int>(k), p, &value))
            return invalid(req, "prob.invalid_geometric");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Geometric CDF",
                        "P(X\\le " + std::to_string(k) + ")=1-(1-p)^k=" +
                            rationalText(value),
                        "prob.geometric_cdf");
        return out;
    }

    SolveOutcome negativeBinomial(const SolveRequest& req,
                                  const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 3) return {};
        long long failures = 0, successes = 0;
        ode::Rational p;
        if (!parseInt(fields[0], &failures) || !parseInt(fields[1], &successes) ||
            !parseRational(fields[2], &p))
            return {};
        ode::Rational value;
        if (!infinit::probability::negativeBinomialPmf(
                static_cast<int>(failures), static_cast<int>(successes), p, &value))
            return invalid(req, "prob.invalid_negative_binomial");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Negative binomial PMF",
                        "P(X=" + std::to_string(failures) + ")=\\binom{" +
                            std::to_string(failures + successes - 1) + "}{" +
                            std::to_string(failures) + "}p^{" +
                            std::to_string(successes) + "}(1-p)^{" +
                            std::to_string(failures) + "}=" + rationalText(value),
                        "prob.negative_binomial_pmf");
        return out;
    }

    SolveOutcome hypergeometric(const SolveRequest& req,
                                const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 4) return {};
        long long population = 0, successes = 0, draws = 0, observed = 0;
        if (!parseInt(fields[0], &population) || !parseInt(fields[1], &successes) ||
            !parseInt(fields[2], &draws) || !parseInt(fields[3], &observed))
            return {};
        ode::Rational value;
        if (!infinit::probability::hypergeometricPmf(
                static_cast<int>(population), static_cast<int>(successes),
                static_cast<int>(draws), static_cast<int>(observed), &value))
            return invalid(req, "prob.invalid_hypergeometric");
        auto out = detail::outcomeFor(req, ode::Num(value));
        detail::addStep(out, "Hypergeometric PMF",
                        "P(X=" + std::to_string(observed) +
                            ")=\\frac{\\binom{K}{k}\\binom{N-K}{n-k}}{\\binom{N}{n}}=" +
                            rationalText(value),
                        "prob.hypergeometric_pmf");
        return out;
    }

    SolveOutcome poissonPmf(const SolveRequest& req,
                            const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 2) return {};
        long long k = 0;
        double lambda = 0.0;
        if (!parseInt(fields[0], &k) || !parseDouble(fields[1], &lambda) || k < 0 ||
            lambda < 0.0)
            return {};
        int ki = 0;
        if (!toSafeInt(k, &ki)) return overflow(req, "exact.limit_exceeded");
        const double value = infinit::probability::poissonPmf(ki, lambda);
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Poisson PMF",
                        "P(X=" + std::to_string(k) + ")=e^{-\\lambda}\\lambda^k/k!\\approx " +
                            numberText(value),
                        "prob.poisson_pmf");
        return out;
    }

    SolveOutcome poissonCdfAction(const SolveRequest& req,
                                  const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 2) return {};
        long long k = 0;
        double lambda = 0.0;
        if (!parseInt(fields[0], &k) || !parseDouble(fields[1], &lambda) || k < 0 ||
            lambda < 0.0)
            return {};
        // The CDF sums k + 1 terms; a huge k would loop forever.
        constexpr long long kMaxPoissonTerms = 100000;
        if (k > kMaxPoissonTerms) return overflow(req, "exact.limit_exceeded");
        const double value = infinit::probability::poissonCdf(static_cast<int>(k), lambda);
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Poisson CDF",
                        "P(X\\le " + std::to_string(k) + ")\\approx " + numberText(value),
                        "prob.poisson_cdf");
        return out;
    }

    // mode 0 = pdf, 1 = cdf, 2 = quantile
    SolveOutcome normal(const SolveRequest& req, const std::string& body,
                        int mode) const {
        auto args = parseDoubleList(body);
        double mu = 0.0, sigma = 1.0;
        if (mode == 2) {
            if (args.size() == 2) { mu = args[1]; }
            if (args.size() == 3) { mu = args[1]; sigma = args[2]; }
            if (args.empty() || args.size() > 3) return {};
        } else {
            if (args.size() == 2) { mu = args[1]; }
            if (args.size() == 3) { mu = args[1]; sigma = args[2]; }
            if (args.empty() || args.size() > 3) return {};
        }
        const double x = args[0];
        double value = 0.0;
        const char* rule = "prob.normal_pdf";
        std::string title = "Normal PDF";
        if (mode == 1) {
            value = infinit::probability::normalCdf(x, mu, sigma);
            rule = "prob.normal_cdf";
            title = "Normal CDF";
        } else if (mode == 2) {
            value = infinit::probability::normalQuantile(x, mu, sigma);
            rule = "prob.normal_quantile";
            title = "Normal quantile";
        } else {
            value = infinit::probability::normalPdf(x, mu, sigma);
        }
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, title, numberText(value), rule);
        return out;
    }

    SolveOutcome gammaCdfAction(const SolveRequest& req,
                                const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 3) return {};
        const double value =
            infinit::probability::gammaCdf(args[0], args[1], args[2]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Gamma CDF", numberText(value), "prob.gamma_cdf");
        return out;
    }

    SolveOutcome betaCdfAction(const SolveRequest& req,
                               const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 3) return {};
        const double value = infinit::probability::betaCdf(args[0], args[1], args[2]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Regularized incomplete beta", numberText(value),
                        "prob.beta_cdf");
        return out;
    }

    SolveOutcome chiSquareCdfAction(const SolveRequest& req,
                                    const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 2) return {};
        const double value = infinit::probability::chiSquareCdf(args[0], args[1]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Chi-square CDF", numberText(value), "prob.chi_square_cdf");
        return out;
    }

    SolveOutcome studentTCdfAction(const SolveRequest& req,
                                   const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 2) return {};
        const double value = infinit::probability::studentTCdf(args[0], args[1]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Student t CDF", numberText(value), "prob.student_t_cdf");
        return out;
    }

    SolveOutcome fCdfAction(const SolveRequest& req,
                            const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 3) return {};
        const double value = infinit::probability::fCdf(args[0], args[1], args[2]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "F CDF", numberText(value), "prob.f_cdf");
        return out;
    }

    SolveOutcome exponentialCdfAction(const SolveRequest& req,
                                      const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 2 || args[0] < 0.0 || !(args[1] > 0.0)) return {};
        const double value = infinit::probability::exponentialCdf(args[0], args[1]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Exponential CDF", numberText(value),
                        "prob.exp_cdf");
        return out;
    }

    SolveOutcome weibullCdfAction(const SolveRequest& req,
                                  const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 3 || args[0] < 0.0 || !(args[1] > 0.0) ||
            !(args[2] > 0.0))
            return {};
        const double value = infinit::probability::weibullCdf(
            args[0], args[1], args[2]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Weibull CDF", numberText(value),
                        "prob.weibull_cdf");
        return out;
    }

    SolveOutcome lognormalCdfAction(const SolveRequest& req,
                                    const std::string& body) const {
        const auto args = parseDoubleList(body);
        if (args.size() != 3 || args[0] < 0.0 || !(args[2] > 0.0)) return {};
        const double value = infinit::probability::lognormalCdf(
            args[0], args[1], args[2]);
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Log-normal CDF", numberText(value),
                        "prob.lognormal_cdf");
        return out;
    }

    SolveOutcome quantileAction(const SolveRequest& req,
                                const std::string& body,
                                const std::string& family) const {
        const auto args = parseDoubleList(body);
        if (args.empty() || !(args[0] > 0.0 && args[0] < 1.0)) return {};
        double value = 0.0;
        if (family == "t") {
            if (args.size() != 2 || !(args[1] > 0.0)) return {};
            value = infinit::probability::studentTQuantile(args[0], args[1]);
        } else if (family == "chi2") {
            if (args.size() != 2 || !(args[1] > 0.0)) return {};
            value = infinit::probability::chiSquareQuantile(args[0], args[1]);
        } else if (family == "f") {
            if (args.size() != 3 || !(args[1] > 0.0) || !(args[2] > 0.0))
                return {};
            value = infinit::probability::fQuantile(args[0], args[1], args[2]);
        } else if (family == "gamma") {
            if (args.size() != 3 || !(args[1] > 0.0) || !(args[2] > 0.0))
                return {};
            value = infinit::probability::gammaQuantile(args[0], args[1], args[2]);
        } else if (family == "beta") {
            if (args.size() != 3 || !(args[1] > 0.0) || !(args[2] > 0.0))
                return {};
            value = infinit::probability::betaQuantile(args[0], args[1], args[2]);
        } else {
            return {};
        }
        if (!std::isfinite(value)) return invalid(req, "prob.invalid_parameters");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, "Quantile", numberText(value),
                        "prob.quantile_" + family);
        return out;
    }

    SolveOutcome multipleRegressionAction(const SolveRequest& req,
                                          const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() < 2) return {};
        const auto y = parseDoubleList(fields[0]);
        std::vector<std::vector<double>> x(y.size());
        for (std::size_t f = 1; f < fields.size(); ++f) {
            const auto column = parseDoubleList(fields[f]);
            if (column.size() != y.size()) return {};
            for (std::size_t i = 0; i < column.size(); ++i)
                x[i].push_back(column[i]);
        }
        if (y.size() < fields.size()) return {};
        infinit::probability::RegressionResult result;
        if (!infinit::probability::multipleLinearRegression(x, y, &result))
            return invalid(req, "stats.invalid_sample");
        std::ostringstream summary;
        summary << "r2=" << numberText(result.rSquared);
        for (std::size_t i = 0; i < result.coefficients.size(); ++i)
            summary << "; b" << i << "=" << numberText(result.coefficients[i]);
        auto out = numericOutcome(req, summary.str(), summary.str());
        detail::addStep(out, "Multiple linear regression", summary.str(),
                        "stats.multireg");
        return out;
    }

    SolveOutcome jacobianDeterminantAction(const SolveRequest& req,
                                           const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        std::vector<Ex> functions;
        for (const auto& text : splitTopLevelBy(fields[0], ',')) {
            detail::ParsedInput p = detail::parseInput(text, "x");
            if (!p.ok) return invalid(req, "expr.parse_error");
            functions.push_back(p.expr);
        }
        std::vector<std::string> variables;
        for (const auto& text : splitTopLevelBy(fields[1], ',')) {
            const std::string name = trimCopy(text);
            if (name.empty()) return invalid(req, "expr.parse_error");
            variables.push_back(name);
        }
        if (functions.size() != variables.size() || functions.empty()) return {};
        const Ex value = infinit::probability::jacobianDeterminant(functions,
                                                                   variables);
        if (!value) return invalid(req, "prob.invalid_parameters");
        auto out = detail::outcomeFor(req, value);
        detail::addStep(out, "Jacobian determinant", detail::latex(value),
                        "prob.jacobian_det");
        return out;
    }

    SolveOutcome mgfPmfAction(const SolveRequest& req,
                              const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto values = parseRationalList(fields[0]);
        const auto probabilities = parseRationalList(fields[1]);
        if (values.empty() || values.size() != probabilities.size()) return {};
        const Ex value = infinit::probability::mgfFromPmf(values, probabilities);
        if (!value) return invalid(req, "prob.invalid_parameters");
        auto out = detail::outcomeFor(req, value);
        detail::addStep(out, "Probability generating function",
                        detail::latex(value), "prob.mgf_pmf");
        return out;
    }

    // ------------------------------------------------------------- statistics

    SolveOutcome describe(const SolveRequest& req,
                          const std::string& body) const {
        const auto sample = parseDoubleList(body);
        if (sample.size() < 2) return {};
        infinit::probability::WelfordStats stats;
        for (double value : sample) stats.push(value);
        std::vector<double> sorted = sample;
        std::sort(sorted.begin(), sorted.end());
        auto median = [](const std::vector<double>& values) {
            const std::size_t n = values.size();
            if (n % 2 == 1) return values[n / 2];
            return 0.5 * (values[n / 2 - 1] + values[n / 2]);
        };
        auto quartile = [](const std::vector<double>& values, double q) {
            const double position = q * static_cast<double>(values.size() - 1);
            const std::size_t low = static_cast<std::size_t>(std::floor(position));
            const std::size_t high = static_cast<std::size_t>(std::ceil(position));
            const double weight = position - static_cast<double>(low);
            return values[low] * (1.0 - weight) + values[high] * weight;
        };
        const double q1 = quartile(sorted, 0.25);
        const double q3 = quartile(sorted, 0.75);
        std::ostringstream summary;
        summary << "mean=" << numberText(stats.mean)
                << "; sd=" << numberText(stats.sampleSd())
                << "; var=" << numberText(stats.sampleVariance())
                << "; median=" << numberText(median(sorted))
                << "; iqr=" << numberText(q3 - q1)
                << "; min=" << numberText(stats.minimum)
                << "; max=" << numberText(stats.maximum)
                << "; n=" << sample.size();
        auto out = numericOutcome(req, summary.str(), summary.str());
        detail::addStep(out, "Descriptive statistics", summary.str(),
                        "stats.describe");
        return out;
    }

    SolveOutcome correlation(const SolveRequest& req, const std::string& body,
                             bool rank) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto x = parseDoubleList(fields[0]);
        const auto y = parseDoubleList(fields[1]);
        if (x.size() != y.size() || x.size() < 2) return {};
        const double value = rank ? infinit::probability::spearmanCorrelation(x, y)
                                  : infinit::probability::pearsonCorrelation(x, y);
        if (!std::isfinite(value)) return invalid(req, "stats.invalid_sample");
        auto out = numericOutcome(req, numberText(value), numberText(value));
        detail::addStep(out, rank ? "Spearman rank correlation"
                                  : "Pearson correlation",
                        (rank ? "\\rho=" : "r=") + numberText(value),
                        rank ? "stats.spearman" : "stats.pearson");
        return out;
    }

    SolveOutcome regression(const SolveRequest& req,
                            const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto x = parseDoubleList(fields[0]);
        const auto y = parseDoubleList(fields[1]);
        if (x.size() != y.size() || x.size() < 3) return {};
        infinit::probability::RegressionResult fit;
        if (!infinit::probability::simpleLinearRegression(x, y, &fit))
            return invalid(req, fit.failure.empty() ? "stats.invalid_regression"
                                                    : fit.failure);
        std::ostringstream summary;
        summary << "intercept=" << numberText(fit.coefficients[0])
                << "; slope=" << numberText(fit.coefficients[1])
                << "; r2=" << numberText(fit.rSquared)
                << "; se=" << numberText(fit.residualStandardError);
        auto out = numericOutcome(req, summary.str(), summary.str());
        // Keep the fitted line readable for negative slopes/intercepts: a
        // literal "2x+-1" is not valid LaTeX.
        std::string equation = "y=";
        if (fit.coefficients[1] != 0.0) equation += numberText(fit.coefficients[1]) + "x";
        if (fit.coefficients[1] == 0.0 || fit.coefficients[0] > 0.0) equation += "+";
        equation += numberText(fit.coefficients[0]);
        detail::addStep(out, "Ordinary least squares", equation,
                        "stats.linear_regression");
        return out;
    }

    SolveOutcome zTestAction(const SolveRequest& req,
                             const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 3) return {};
        const auto sample = parseDoubleList(fields[0]);
        double mu = 0.0, sigma = 0.0;
        if (sample.empty() || !parseDouble(fields[1], &mu) ||
            !parseDouble(fields[2], &sigma))
            return {};
        infinit::probability::TestResult result;
        if (!infinit::probability::zTest(sample, mu, sigma, &result))
            return invalid(req, "stats.invalid_test");
        return testOutcome(req, result, "z-test", "stats.z_test");
    }

    SolveOutcome oneSampleT(const SolveRequest& req,
                            const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto sample = parseDoubleList(fields[0]);
        double mu = 0.0;
        if (sample.size() < 2 || !parseDouble(fields[1], &mu)) return {};
        infinit::probability::TestResult result;
        if (!infinit::probability::oneSampleTTest(sample, mu, &result))
            return invalid(req, "stats.invalid_test");
        return testOutcome(req, result, "One-sample t-test", "stats.t_test");
    }

    SolveOutcome twoSampleT(const SolveRequest& req,
                            const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 3) return {};
        const auto a = parseDoubleList(fields[0]);
        const auto b = parseDoubleList(fields[1]);
        long long paired = 0;
        if (!parseInt(fields[2], &paired)) return {};
        infinit::probability::TestResult result;
        if (!infinit::probability::twoSampleTTest(a, b, paired != 0, &result))
            return invalid(req, "stats.invalid_test");
        return testOutcome(req, result, paired != 0 ? "Paired t-test"
                                                    : "Two-sample t-test",
                           "stats.t_test");
    }

    SolveOutcome goodnessOfFit(const SolveRequest& req,
                               const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto observed = parseDoubleList(fields[0]);
        const auto expected = parseDoubleList(fields[1]);
        infinit::probability::TestResult result;
        if (!infinit::probability::chiSquareGoodnessOfFit(observed, expected,
                                                          &result))
            return invalid(req, "stats.invalid_test");
        return testOutcome(req, result, "Chi-square goodness of fit",
                           "stats.chi_square_gof");
    }

    SolveOutcome independence(const SolveRequest& req,
                              const std::string& body) const {
        std::vector<std::vector<double>> table;
        for (const auto& row : splitTopLevelBy(body, ';')) {
            table.push_back(parseDoubleList(row));
            if (table.back().empty()) return {};
        }
        infinit::probability::TestResult result;
        if (!infinit::probability::chiSquareIndependence(table, &result))
            return invalid(req, "stats.invalid_test");
        return testOutcome(req, result, "Chi-square independence",
                           "stats.chi_square_independence");
    }

    SolveOutcome anova(const SolveRequest& req,
                       const std::string& body) const {
        std::vector<std::vector<double>> groups;
        for (const auto& group : splitTopLevelBy(body, '|')) {
            groups.push_back(parseDoubleList(group));
            if (groups.back().empty()) return {};
        }
        infinit::probability::TestResult result;
        if (!infinit::probability::oneWayAnova(groups, &result))
            return invalid(req, "stats.invalid_test");
        return testOutcome(req, result, "One-way ANOVA", "stats.anova");
    }

    SolveOutcome confidence(const SolveRequest& req,
                            const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const auto sample = parseDoubleList(fields[0]);
        double level = 0.0;
        if (sample.size() < 2 || !parseDouble(fields[1], &level)) return {};
        double lower = 0.0, upper = 0.0;
        if (!infinit::probability::confidenceIntervalMean(sample, level, &lower,
                                                          &upper))
            return invalid(req, "stats.invalid_test");
        const std::string summary =
            "[" + numberText(lower) + ", " + numberText(upper) + "]";
        auto out = numericOutcome(req, summary, "\\left[" + numberText(lower) +
                                                    ",\\," + numberText(upper) +
                                                    "\\right]");
        detail::addStep(out, "Confidence interval for the mean", summary,
                        "stats.confidence_interval");
        return out;
    }

    SolveOutcome testOutcome(const SolveRequest& req,
                             const infinit::probability::TestResult& result,
                             const std::string& title,
                             const std::string& rule) const {
        if (!result.ok) return invalid(req, "stats.invalid_test");
        std::ostringstream summary;
        summary << "statistic=" << numberText(result.statistic)
                << "; p=" << numberText(result.pValue);
        if (std::isfinite(result.degreesOfFreedom) &&
            result.degreesOfFreedom > 0.0) {
            summary << "; df=" << numberText(result.degreesOfFreedom);
        }
        auto out = numericOutcome(req, summary.str(), summary.str());
        detail::addStep(out, title, summary.str(), rule);
        return out;
    }

    // ---------------------------------------------------------- Markov chains

    bool readTransition(const std::vector<std::string>& fields, std::size_t from,
                        std::vector<std::vector<ode::Rational>>* matrix,
                        std::vector<ode::Rational>* flat) const {
        long long n = 0;
        if (from >= fields.size() || !parseInt(fields[from], &n) || n <= 0 ||
            n > 64)
            return false;
        flat->clear();
        for (std::size_t i = from + 1; i < fields.size(); ++i) {
            const auto values = parseRationalList(fields[i]);
            if (values.empty()) return false;
            for (const auto& value : values) flat->push_back(value);
        }
        if (flat->size() != static_cast<std::size_t>(n) * static_cast<std::size_t>(n))
            return false;
        matrix->assign(static_cast<std::size_t>(n),
                       std::vector<ode::Rational>(static_cast<std::size_t>(n)));
        for (long long i = 0; i < n; ++i)
            for (long long j = 0; j < n; ++j)
                (*matrix)[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] =
                    (*flat)[static_cast<std::size_t>(i * n + j)];
        return true;
    }

    SolveOutcome markov(const SolveRequest& req, const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        std::vector<std::vector<ode::Rational>> transition;
        std::vector<ode::Rational> flat;
        if (!readTransition(fields, 0, &transition, &flat)) return {};
        infinit::probability::MarkovChainResult analysis;
        if (!infinit::probability::analyzeMarkovChain(transition, &analysis))
            return invalid(req, "prob.invalid_stochastic_matrix");

        std::string list;
        for (std::size_t d = 0; d < analysis.stationary.size(); ++d) {
            if (d) list += " | ";
            list += "[";
            for (std::size_t i = 0; i < analysis.stationary[d].size(); ++i) {
                if (i) list += ",";
                list += rationalText(analysis.stationary[d][i]);
            }
            list += "]";
        }
        std::string summary = "unique=";
        summary += analysis.unique ? "true" : "false";
        summary += "; stationary=" + (list.empty() ? std::string("none") : list);
        auto out = plainOutcome(req, summary,
                                "\\pi=\\left(" + list + "\\right)");
        detail::addStep(out, "Stationary distribution",
                        "\\pi P=\\pi,\\quad \\sum_i\\pi_i=1", "prob.markov_stationary");
        return out;
    }

    SolveOutcome markovPowerAction(const SolveRequest& req,
                                   const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() < 2) return {};
        long long steps = 0;
        if (!parseInt(fields.back(), &steps) || steps < 0) return {};
        std::vector<std::string> matrixFields(fields.begin(), fields.end() - 1);
        std::vector<std::vector<ode::Rational>> transition;
        std::vector<ode::Rational> flat;
        if (!readTransition(matrixFields, 0, &transition, &flat)) return {};
        std::vector<std::vector<ode::Rational>> power;
        if (!infinit::probability::markovPower(transition,
                                               static_cast<int>(steps), &power))
            return invalid(req, "prob.invalid_stochastic_matrix");
        std::string list;
        for (const auto& row : power) {
            if (!list.empty()) list += "; ";
            list += "[";
            for (std::size_t i = 0; i < row.size(); ++i) {
                if (i) list += ",";
                list += rationalText(row[i]);
            }
            list += "]";
        }
        auto out = plainOutcome(req, "P^" + std::to_string(steps) + "=" + list,
                                "P^{" + std::to_string(steps) + "}=" + list);
        detail::addStep(out, "Markov transition matrix power", list,
                        "prob.markov_power");
        return out;
    }

    SolveOutcome binomialMgfAction(const SolveRequest& req,
                                   const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ',');
        if (fields.size() != 2) return {};
        long long n = 0;
        ode::Rational p;
        if (!parseInt(fields[0], &n) || !parseRational(fields[1], &p) || n < 0)
            return {};
        const ode::Ex mgf = infinit::probability::binomialMgf(static_cast<int>(n), p);
        if (!mgf) return invalid(req, "prob.invalid_parameters");
        auto out = detail::outcomeFor(req, mgf);
        detail::addStep(out, "Moment generating function",
                        "M_X(t)=\\left(1-p+pe^{t}\\right)^{n}",
                        "prob.binomial_mgf");
        return out;
    }


    SolveOutcome moments(const SolveRequest& req, const std::string& body) const {
        const auto fields = splitTopLevelBy(body, ';');
        if (fields.size() != 2) return {};
        const std::string family = trimCopy(fields[0]);
        infinit::probability::MomentSummary summary;
        if (family == "binomial") {
            const auto args = splitTopLevelBy(fields[1], ',');
            long long n = 0;
            ode::Rational p;
            if (args.size() != 2 || !parseInt(args[0], &n) ||
                !parseRational(args[1], &p))
                return {};
            summary = infinit::probability::binomialMoments(static_cast<int>(n), p);
        } else if (family == "geometric") {
            ode::Rational p;
            if (!parseRational(fields[1], &p)) return {};
            summary = infinit::probability::geometricMoments(p);
        } else if (family == "negbinom") {
            const auto args = splitTopLevelBy(fields[1], ',');
            long long r = 0;
            ode::Rational p;
            if (args.size() != 2 || !parseInt(args[0], &r) ||
                !parseRational(args[1], &p))
                return {};
            summary = infinit::probability::negativeBinomialMoments(
                static_cast<int>(r), p);
        } else if (family == "poisson") {
            double lambda = 0.0;
            if (!parseDouble(fields[1], &lambda)) return {};
            summary = infinit::probability::poissonMoments(lambda);
        } else if (family == "normal") {
            const auto args = parseDoubleList(fields[1]);
            if (args.size() != 2) return {};
            summary = infinit::probability::normalMoments(args[0], args[1]);
        } else if (family == "exponential") {
            double rate = 0.0;
            if (!parseDouble(fields[1], &rate)) return {};
            summary = infinit::probability::exponentialMoments(rate);
        } else {
            return {};
        }
        if (!summary.ok) return invalid(req, "prob.invalid_parameters");

        std::ostringstream text;
        std::string latex;
        if (summary.exact) {
            text << "mean=" << rationalText(summary.meanExact)
                 << "; variance=" << rationalText(summary.varianceExact);
            latex = "E[X]=" + rationalText(summary.meanExact) +
                    ",\\quad \\operatorname{Var}(X)=" +
                    rationalText(summary.varianceExact);
        } else {
            text << "mean=" << numberText(summary.mean)
                 << "; variance=" << numberText(summary.variance);
            latex = "E[X]=" + numberText(summary.mean) +
                    ",\\quad \\operatorname{Var}(X)=" + numberText(summary.variance);
        }
        text << "; skewness=" << numberText(summary.skewness)
             << "; excess_kurtosis=" << numberText(summary.excessKurtosis);

        SolveOutcome out = summary.exact
                               ? plainOutcome(req, text.str(), latex)
                               : numericOutcome(req, text.str(), latex);
        detail::addStep(out, "Distribution moments", text.str(),
                        "prob.moments");
        return out;
    }

    SolveOutcome invalid(const SolveRequest& req,
                         const std::string& code) const {
        SolveOutcome out;
        out.handled = true;
        out.closed_form = false;
        out.numeric_only = false;
        out.result_ir = req.input_ir;
        out.result_expr = "invalid input";
        out.result_latex = "\\text{invalid input}";
        out.diagnostic_code = code;
        return out;
    }

    SolveOutcome overflow(const SolveRequest& req,
                          const std::string& code) const {
        SolveOutcome out;
        out.handled = true;
        out.closed_form = false;
        out.numeric_only = false;
        out.result_ir = req.input_ir;
        out.result_expr = "numeric overflow";
        out.result_latex = "\\text{numeric overflow}";
        out.diagnostic_code = code;
        return out;
    }
};

} // namespace

std::unique_ptr<ISolverPlugin> makeDiscreteProbabilityPlugin() {
    return std::make_unique<DiscreteProbabilityPlugin>();
}

} // namespace calc_kernel
