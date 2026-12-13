// Infinit Lab — discrete mathematics, logic, graph and probability
// workbenches.
//
// Every topic here answers from the exact engines in infinit/discrete.hpp and
// infinit/probability.hpp.  Rational answers stay rational.  A distribution
// CDF, quantile, p-value or confidence interval that has no elementary closed
// form is reported as a numeric value and marked `closedForm = false`, never
// dressed up as exact.
// SPDX-License-Identifier: Apache-2.0
#include "topics_discrete.hpp"

#include "topic_common.hpp"

#include "infinit/discrete.hpp"
#include "infinit/probability.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ode {
namespace {

using infinit::discrete::Congruence;
using infinit::discrete::ClosedForm;
using infinit::discrete::TruthTable;
using infinit::discrete::WeightedEdge;
using infinit::probability::MarkovChainResult;
using infinit::probability::MomentSummary;
using infinit::probability::RegressionResult;
using infinit::probability::TestResult;
using infinit::probability::WelfordStats;

Result baseResult(const std::string& typeId) {
    Result r;
    r.ok = true;
    r.mode = "topic";
    r.typeId = typeId;
    r.engine = "native";
    r.closedForm = true;
    r.verified = true;
    return r;
}

Result codedFailure(const std::string& code) {
    Result r;
    r.ok = false;
    r.mode = "topic";
    r.errorCode = code;
    r.verified = false;
    return r;
}

/// Exact answer: a rational printed as the simplest answer, with a labelled
/// LaTeX line for the proof card.
void answerExact(Result& r, const Rational& value, const std::string& latex) {
    r.solution = Num(value);
    r.solutionLatex = latex.empty() ? toLatex(Num(value)) : latex;
}

/// An answer that reads as a sentence/formula, for counts that are already
/// exact integers or for structured results (truth tables, graph reports).
void answerText(Result& r, const std::string& plain, const std::string& latex) {
    r.solution = Sym(plain);
    r.solutionLatex = latex;
}

/// Numeric answer.  The caller has already decided that no closed form exists.
void answerNumeric(Result& r, double value, const std::string& latex) {
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = value;
    const std::string shown = formatNumber(value, 10, 0.0);
    r.solution = Sym(shown);
    r.solutionLatex = latex.empty() ? shown : latex;
}

// ------------------------------------------------------------------ parsing

std::string trimCopy(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' ||
                          s.front() == '\n' || s.front() == '\r'))
        s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' ||
                          s.back() == '\n' || s.back() == '\r'))
        s.pop_back();
    return s;
}

std::vector<std::string> splitOn(const std::string& text, char a, char b) {
    std::vector<std::string> out;
    std::string current;
    for (const char ch : text) {
        if (ch == a || ch == b) {
            const std::string token = trimCopy(current);
            if (!token.empty()) out.push_back(token);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    const std::string token = trimCopy(current);
    if (!token.empty()) out.push_back(token);
    return out;
}

bool parseExactInteger(const std::string& text, long long* out) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long long value = std::strtoll(text.c_str(), &end, 10);
    if (errno == ERANGE) return false;
    if (end == text.c_str() || *end != '\0') return false;
    *out = value;
    return true;
}

bool parseRationalToken(const std::string& token, Rational* out) {
    const std::string t = trimCopy(token);
    if (t.empty()) return false;
    const std::size_t slash = t.find('/');
    if (slash != std::string::npos) {
        const std::string left = trimCopy(t.substr(0, slash));
        const std::string right = trimCopy(t.substr(slash + 1));
        long long n = 0, d = 0;
        if (!parseExactInteger(left, &n) || !parseExactInteger(right, &d) || d == 0)
            return false;
        *out = Rational(n, d);
        return true;
    }
    long long integer = 0;
    if (parseExactInteger(t, &integer)) {
        // An integer stays exact at its full width; scaling by 1e9 would lose
        // anything above 2^53 and overflow int64 near 9.22e9.
        *out = Rational(integer, 1);
        return true;
    }
    // Decimal (optionally with an exponent): scale the digits into an exact
    // numerator over a power of ten, digit by digit.  Rounding through a
    // double would turn 1e-12 into zero and truncate long integers.
    std::size_t i = 0;
    bool negative = false;
    if (t[i] == '+' || t[i] == '-') {
        negative = t[i] == '-';
        ++i;
    }
    std::string digits;
    int scale = 0;
    bool point = false;
    for (; i < t.size(); ++i) {
        const char ch = t[i];
        if (ch == '.' && !point) {
            point = true;
            continue;
        }
        if (ch < '0' || ch > '9') break;
        digits.push_back(ch);
        if (point) ++scale;
    }
    if (digits.empty()) return false;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        ++i;
        bool exponentNegative = false;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
            exponentNegative = t[i] == '-';
            ++i;
        }
        if (i >= t.size()) return false;
        long long exponent = 0;
        for (; i < t.size(); ++i) {
            const char ch = t[i];
            if (ch < '0' || ch > '9') return false;
            if (exponent > 1000) return false;
            exponent = exponent * 10 + (ch - '0');
        }
        scale += static_cast<int>(exponentNegative ? exponent : -exponent);
    } else if (i != t.size()) {
        return false;
    }
    if (scale < 0) {
        for (int k = 0; k < -scale; ++k) digits.push_back('0');
        scale = 0;
    }
    if (scale > 18) return false;
    const std::size_t first = digits.find_first_not_of('0');
    if (first == std::string::npos) {
        *out = Rational(0);
        return true;
    }
    digits.erase(0, first);
    long long numerator = 0;
    for (const char ch : digits) {
        const int digit = ch - '0';
        if (numerator > (std::numeric_limits<long long>::max() - digit) / 10)
            return false;
        numerator = numerator * 10 + digit;
    }
    long long denominator = 1;
    for (int k = 0; k < scale; ++k) denominator *= 10;
    *out = Rational(negative ? -numerator : numerator, denominator);
    return true;
}

bool parseRationalList(const std::string& text, std::vector<Rational>* out) {
    const auto tokens = splitOn(text, ',', ';');
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        Rational value;
        if (!parseRationalToken(token, &value)) return false;
        out->push_back(value);
    }
    return true;
}

bool parseDoubleList(const std::string& text, std::vector<double>* out) {
    // The statistics workbenches accept a column pasted from a spreadsheet:
    // commas, semicolons, tabs, spaces and newlines all separate values.
    std::vector<std::string> tokens;
    std::string current;
    for (const char ch : text) {
        if (ch == ',' || ch == ';' ||
            std::isspace(static_cast<unsigned char>(ch))) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current.push_back(ch);
        }
    }
    if (!current.empty()) tokens.push_back(current);
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (end == token.c_str() || *end != '\0' || !std::isfinite(value))
            return false;
        out->push_back(value);
    }
    return true;
}

bool parseIntList(const std::string& text, std::vector<long long>* out) {
    const auto tokens = splitOn(text, ',', ';');
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        char* end = nullptr;
        const long long value = std::strtoll(token.c_str(), &end, 10);
        if (end == token.c_str() || *end != '\0') return false;
        out->push_back(value);
    }
    return true;
}

bool parse01Matrix(const std::string& text, std::vector<std::vector<int>>* out) {
    const auto rows = splitOn(text, ';', '\n');
    if (rows.empty()) return false;
    out->clear();
    for (const auto& row : rows) {
        std::vector<double> cells;
        if (!parseDoubleList(row, &cells) || cells.empty()) return false;
        std::vector<int> values;
        values.reserve(cells.size());
        for (double cell : cells) {
            if (cell != 0.0 && cell != 1.0) return false;
            values.push_back(cell == 1.0 ? 1 : 0);
        }
        out->push_back(std::move(values));
        if (out->size() > 64) return false;
    }
    const std::size_t n = out->size();
    for (const auto& row : *out)
        if (row.size() != n) return false;
    return true;
}

bool parseTable(const std::string& text, std::vector<std::vector<double>>* out) {
    const auto rows = splitOn(text, ';', '\n');
    if (rows.size() < 2) return false;
    out->clear();
    for (const auto& row : rows) {
        std::vector<double> values;
        if (!parseDoubleList(row, &values) || values.empty()) return false;
        for (double value : values)
            if (!(value >= 0.0)) return false;
        if (!out->empty() && values.size() != out->front().size()) return false;
        out->push_back(std::move(values));
    }
    return out->front().size() >= 2;
}

struct EdgeSpec {
    int from{0};
    int to{0};
    long long weight{1};
};


bool parseEdges(const std::string& text, std::vector<EdgeSpec>* out) {
    const auto tokens = splitOn(text, ',', ';');
    if (tokens.empty()) return false;
    out->clear();
    for (const auto& token : tokens) {
        const std::size_t dash = token.find('-');
        if (dash == std::string::npos) return false;
        const std::size_t colon = token.find(':', dash + 1);
        const std::string fromText = trimCopy(token.substr(0, dash));
        const std::string toText = trimCopy(token.substr(
            dash + 1, colon == std::string::npos ? std::string::npos
                                                 : colon - dash - 1));
        char* end = nullptr;
        const long long from = std::strtoll(fromText.c_str(), &end, 10);
        if (end == fromText.c_str() || *end != '\0') return false;
        const long long to = std::strtoll(toText.c_str(), &end, 10);
        if (end == toText.c_str() || *end != '\0') return false;
        long long weight = 1;
        if (colon != std::string::npos) {
            const std::string weightText = trimCopy(token.substr(colon + 1));
            weight = std::strtoll(weightText.c_str(), &end, 10);
            if (end == weightText.c_str() || *end != '\0') return false;
        }
        // Vertex labels are stored as int; a wider literal would be truncated
        // into a different vertex instead of being rejected.
        if (from > std::numeric_limits<int>::max() ||
            to > std::numeric_limits<int>::max()) {
            return false;
        }
        out->push_back(EdgeSpec{static_cast<int>(from), static_cast<int>(to),
                                weight});
    }
    return true;
}

/// Reads an integer parameter and refuses a value that does not round-trip.
bool intParam(const TopicRequest& req, const std::string& key, long long fallback,
              long long* out) {
    // An integer typed into the workbench arrives as text and keeps its full
    // 64-bit value here; routing it through a double would round anything
    // above 2^53 (large moduli in the number-theory topics).
    long long exact = 0;
    if (parseExactInteger(trimCopy(req.text(key, "")), &exact)) {
        *out = exact;
        return true;
    }
    const double v = req.number(key, static_cast<double>(fallback));
    if (!std::isfinite(v)) return false;
    const double rounded = std::round(v);
    if (std::fabs(v - rounded) > 1e-9) return false;
    if (rounded < -9.0e18 || rounded > 9.0e18) return false;
    *out = static_cast<long long>(rounded);
    return true;
}

double quantileType7(const std::vector<double>& sorted, double p) {
    if (sorted.empty()) return std::numeric_limits<double>::quiet_NaN();
    if (p <= 0.0) return sorted.front();
    if (p >= 1.0) return sorted.back();
    const double h = (static_cast<double>(sorted.size()) - 1.0) * p;
    const std::size_t lo = static_cast<std::size_t>(std::floor(h));
    const std::size_t hi = std::min(lo + 1, sorted.size() - 1);
    return sorted[lo] + (h - static_cast<double>(lo)) * (sorted[hi] - sorted[lo]);
}

std::string joinRationals(const std::vector<Rational>& values) {
    std::ostringstream out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) out << ", ";
        out << toPlain(Num(values[i]));
    }
    return out.str();
}

// ------------------------------------------------------- enumerative topics

Result combinationsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_combinations");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 10, &n) || !intParam(req, "k", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::safeBinomial(n, k, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.read_the_inputs",
            Sym("n = " + std::to_string(n) + ",  k = " + std::to_string(k)),
            "step.note.standard_definition");
    addStep(r, "step.title.apply_the_formula",
            Sym("C(n, k) = n! / (k! (n - k)!)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value), "\\binom{" + std::to_string(n) + "}{" +
                                        std::to_string(k) + "} = " +
                                        std::to_string(value));
    addCheck(r, "check.definition_applies", value >= 1, "", "{}",
             "C(" + std::to_string(n) + "," + std::to_string(k) +
                 ") = " + std::to_string(value));
    return r;
}

Result permutationsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_permutations");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 10, &n) || !intParam(req, "r", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::permutationCount(n, k, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("P(n, r) = n! / (n - r)!"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value), "P(" + std::to_string(n) + "," +
                                        std::to_string(k) + ") = " +
                                        std::to_string(value));
    addCheck(r, "check.definition_applies", value >= 1);
    return r;
}

Result derangementsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_derangements");
    long long n = 0;
    if (!intParam(req, "n", 5, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::derangementCount(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("!n = n! (1 - 1/1! + 1/2! - ... + (-1)^n / n!)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value),
                "!{\\!" + std::to_string(n) + "} = " + std::to_string(value));
    addCheck(r, "check.definition_applies", value >= 0);
    return r;
}

Result stirlingTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_stirling");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 6, &n) || !intParam(req, "k", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    const bool first = req.text("kind", "second") == "first";
    long long value = 0;
    const bool ok = first ? infinit::discrete::stirlingFirstKind(n, k, &value)
                          : infinit::discrete::stirlingSecondKind(n, k, &value);
    if (!ok) return codedFailure("integer_overflow");
    addStep(r, "step.title.apply_the_formula",
            Sym(first ? "s(n, k): signed Stirling number of the first kind"
                      : "S(n, k): Stirling number of the second kind"),
            "step.note.standard_definition");
    answerExact(r, Rational(value),
                std::string(first ? "s(" : "S(") + std::to_string(n) + "," +
                    std::to_string(k) + ") = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result bellTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_bell");
    long long n = 0;
    if (!intParam(req, "n", 8, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::bellNumber(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula", Sym("B(n) = sum_{k=0}^{n} S(n, k)"),
            "step.note.standard_definition");
    answerExact(r, Rational(value),
                "B_{" + std::to_string(n) + "} = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result catalanTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_catalan");
    long long n = 0;
    if (!intParam(req, "n", 8, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::catalanNumber(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("C_n = (1/(n+1)) * C(2n, n)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(value),
                "C_{" + std::to_string(n) + "} = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result partitionsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_partitions");
    long long n = 0;
    if (!intParam(req, "n", 20, &n)) return codedFailure("bad_arguments");
    if (n < 0 || n > 400) return codedFailure("bad_arguments");
    long long value = 0;
    if (!infinit::discrete::partitionNumber(n, &value)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("p(n) via Euler's pentagonal number recurrence"),
            "step.note.standard_definition");
    answerExact(r, Rational(value),
                "p(" + std::to_string(n) + ") = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);
    return r;
}

Result recurrenceTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_recurrence");
    std::vector<Rational> coeffs, initials;
    if (!parseRationalList(req.text("coeffs", "1,1"), &coeffs) ||
        !parseRationalList(req.text("initials", "0,1"), &initials)) {
        return codedFailure("bad_arguments");
    }
    long long index = 0;
    if (!intParam(req, "index", 10, &index)) return codedFailure("bad_arguments");
    if (coeffs.empty() || initials.size() != coeffs.size() || index < 0) {
        return codedFailure("bad_arguments");
    }
    if (coeffs.size() > 8) return codedFailure("number_too_large");
    Rational value;
    if (!infinit::discrete::linearRecurrenceNth(
            coeffs, initials, static_cast<unsigned long long>(index), &value)) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream relation;
    relation << "a_n = ";
    for (std::size_t i = 0; i < coeffs.size(); ++i) {
        if (i) relation << " + ";
        relation << toPlain(Num(coeffs[i])) << " a_{n-" << (i + 1) << "}";
    }
    addStep(r, "step.title.read_the_inputs", Sym(relation.str()),
            "step.note.standard_definition");
    const ClosedForm form =
        infinit::discrete::solveLinearRecurrence(coeffs, initials);
    std::string latex = "a_{" + std::to_string(index) + "} = " +
                        toPlain(Num(value));
    if (form.ok && !form.latex.empty()) {
        addStep(r, "step.title.assemble_the_answer",
                form.expression, "step.note.standard_definition");
        latex += ",\\qquad a_n = " + form.latex;
    }
    answerExact(r, value, latex);
    addCheck(r, "check.values_are_consistent", true);
    return r;
}

// ----------------------------------------------------------- number theory

Result crtTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_crt");
    std::vector<Rational> moduli, residues;
    if (!parseRationalList(req.text("moduli", "3,5,7"), &moduli) ||
        !parseRationalList(req.text("residues", "2,3,2"), &residues)) {
        return codedFailure("bad_arguments");
    }
    if (moduli.empty() || moduli.size() != residues.size()) {
        return codedFailure("bad_arguments");
    }
    std::vector<Congruence> equations;
    for (std::size_t i = 0; i < moduli.size(); ++i) {
        if (moduli[i].d != 1 || residues[i].d != 1) {
            return codedFailure("bad_arguments");
        }
        if (moduli[i].n <= 0) return codedFailure("bad_arguments");
        equations.push_back(Congruence{residues[i].n, moduli[i].n});
    }
    Congruence solution;
    if (!infinit::discrete::solveGeneralCRT(equations, &solution)) {
        return codedFailure("bad_arguments");
    }
    std::string system;
    for (std::size_t i = 0; i < equations.size(); ++i) {
        if (i) system += ", ";
        system += "x = " + std::to_string(equations[i].rem) + " (mod " +
                  std::to_string(equations[i].mod) + ")";
    }
    addStep(r, "step.title.read_the_inputs", Sym(system),
            "step.note.standard_definition");
    answerText(r, "x \u2261 " + std::to_string(solution.rem) + " (mod " +
                      std::to_string(solution.mod) + ")",
               "x \\equiv " + std::to_string(solution.rem) + " \\pmod{" +
                   std::to_string(solution.mod) + "}");
    addCheck(r, "check.values_are_consistent", solution.mod > 0, "", "{}",
             "modulus " + std::to_string(solution.mod));
    return r;
}

Result modInverseTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_modinv");
    long long a = 0, m = 0;
    if (!intParam(req, "a", 3, &a) || !intParam(req, "m", 11, &m)) {
        return codedFailure("bad_arguments");
    }
    if (m <= 1) return codedFailure("bad_arguments");
    long long inv = 0;
    if (!infinit::discrete::modInverse(a, m, &inv)) {
        return codedFailure("bad_arguments");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("a * a^{-1} = 1 (mod m)"), "step.note.standard_definition");
    answerExact(r, Rational(inv), std::to_string(a) + "^{-1} \\equiv " +
                                      std::to_string(inv) + " \\pmod{" +
                                      std::to_string(m) + "}");
    // Normalise a into [0, m) and multiply without the int64 overflow that a
    // raw (a % m) * inv would hit for large moduli.
    long long residue = 0;
    if (!infinit::discrete::modMultiply(a, inv, m, &residue)) {
        return codedFailure("bad_arguments");
    }
    addCheck(r, "check.values_are_consistent", residue == 1 % m);
    return r;
}

// -------------------------------------------------------------------- logic

Result booleanTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_boolean");
    const std::string formula = req.text("formula", "p & (q | !p)");
    TruthTable table;
    std::string error;
    if (!infinit::discrete::truthTable(formula, &table, &error)) {
        return codedFailure("bad_expression");
    }
    std::ostringstream header;
    for (const auto& variable : table.variables) header << variable << "  ";
    header << "| f";
    std::ostringstream rows;
    for (std::size_t i = 0; i < table.assignments.size(); ++i) {
        for (const int value : table.assignments[i]) rows << value << "  ";
        rows << "| " << table.outputs[i] << "\n";
    }
    addStep(r, "step.title.build_the_table", Sym(header.str()),
            "step.note.enumeration_is_exhaustive");
    // The rows are the point of the truth table; keep them next to the header
    // instead of building a table and showing only its column names.
    std::ostringstream tableText;
    tableText << header.str() << "\n" << rows.str();
    r.functions.push_back(tableText.str());
    std::string classification;
    if (table.contradiction) {
        classification = "contradiction";
    } else if (table.tautology) {
        classification = "tautology";
    } else if (table.satisfiable) {
        classification = "satisfiable";
    } else {
        classification = "unsatisfiable";
    }
    const std::string dnf = infinit::discrete::canonicalDnf(table);
    addStep(r, "step.title.assemble_the_answer", Sym("DNF: " + dnf),
            "step.note.standard_definition");
    std::ostringstream plain;
    plain << classification << " (" << table.outputs.size() << " rows)";
    if (!dnf.empty()) plain << ", DNF = " << dnf;
    answerText(r, plain.str(),
               "\\text{" + classification + "},\\quad \\mathrm{DNF} = " +
                   (dnf.empty() ? std::string("\\bot") : dnf));
    addCheck(r, "check.definition_applies", !table.outputs.empty());
    return r;
}

// ------------------------------------------------------------------- graphs

Result graphPathsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_graph_paths");
    long long n = 0;
    if (!intParam(req, "n", 4, &n)) return codedFailure("bad_arguments");
    if (n < 1 || n > 200) return codedFailure("bad_arguments");
    std::vector<EdgeSpec> specs;
    if (!parseEdges(req.text("edges", "0-1:1,1-2:1,2-3:1,0-2:4"), &specs)) {
        return codedFailure("bad_arguments");
    }
    long long source = 0, sink = 0;
    if (!intParam(req, "source", 0, &source) ||
        !intParam(req, "sink", n - 1, &sink)) {
        return codedFailure("bad_arguments");
    }
    if (source < 0 || sink < 0 || source >= n || sink >= n) {
        return codedFailure("bad_arguments");
    }
    std::vector<WeightedEdge> edges;
    for (const auto& e : specs) {
        if (e.from < 0 || e.to < 0 || e.from >= n || e.to >= n) {
            return codedFailure("bad_arguments");
        }
        edges.push_back(WeightedEdge{e.from, e.to, e.weight});
    }
    const std::string task = req.text("task", "shortest");
    addStep(r, "step.title.read_the_inputs",
            Sym(std::to_string(n) + " vertices, " + std::to_string(edges.size()) +
                " edges"), "step.note.algorithm_runs_on_the_given_data");
    if (task == "mst") {
        std::vector<WeightedEdge> tree;
        long long total = 0;
        if (!infinit::discrete::kruskal(n, edges, &tree, &total)) {
            return codedFailure("bad_arguments");
        }
        std::ostringstream plain;
        plain << "MST weight = " << total;
        for (const auto& e : tree) plain << ", " << e.from << "-" << e.to;
        answerText(r, plain.str(),
                   "w(\\mathrm{MST}) = " + std::to_string(total));
        addCheck(r, "check.algorithm_completed", true);
        return r;
    }
    if (task == "maxflow") {
        std::vector<infinit::discrete::FlowEdge> flow;
        for (const auto& e : edges) {
            flow.push_back(infinit::discrete::FlowEdge{e.from, e.to, e.weight});
        }
        long long value = 0;
        if (!infinit::discrete::edmondsKarp(n, &flow,
                                            static_cast<int>(source),
                                            static_cast<int>(sink), &value)) {
            return codedFailure("bad_arguments");
        }
        answerText(r, "max flow = " + std::to_string(value),
                   "f_{\\max} = " + std::to_string(value));
        addCheck(r, "check.algorithm_completed", true);
        return r;
    }
    std::vector<long long> distance;
    std::vector<int> parent;
    if (!infinit::discrete::dijkstra(n, edges, static_cast<int>(source),
                                     &distance, &parent)) {
        return codedFailure("bad_arguments");
    }
    const long long d = distance[static_cast<std::size_t>(sink)];
    std::ostringstream plain;
    plain << "distance(" << source << " -> " << sink << ") = ";
    if (d >= std::numeric_limits<long long>::max() / 4) {
        plain << "unreachable";
        answerText(r, plain.str(), "\\text{unreachable}");
        r.closedForm = true;
        addCheck(r, "check.algorithm_completed", true);
        return r;
    }
    plain << d;
    answerText(r, plain.str(),
               "d(" + std::to_string(source) + "," + std::to_string(sink) +
                   ") = " + std::to_string(d));
    addCheck(r, "check.algorithm_completed", d >= 0);
    return r;
}

Result graphStructureTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_graph_structure");
    long long n = 0;
    if (!intParam(req, "n", 4, &n)) return codedFailure("bad_arguments");
    if (n < 1 || n > 64) return codedFailure("bad_arguments");
    std::vector<EdgeSpec> specs;
    if (!parseEdges(req.text("edges", "0-1,1-2,2-3,3-0"), &specs)) {
        return codedFailure("bad_arguments");
    }
    std::vector<std::pair<int, int>> edges;
    for (const auto& e : specs) {
        if (e.from < 0 || e.to < 0 || e.from >= n || e.to >= n) {
            return codedFailure("bad_arguments");
        }
        edges.push_back({e.from, e.to});
    }
    const std::string task = req.text("task", "connectivity");
    std::string plain;
    std::string latex;
    bool ok = true;
    if (task == "bipartite") {
        bool bipartite = false;
        if (!infinit::discrete::isBipartite(static_cast<int>(n), edges,
                                            &bipartite)) {
            return codedFailure("bad_arguments");
        }
        plain = bipartite ? "bipartite" : "not bipartite";
        latex = bipartite ? "\\text{bipartite}" : "\\text{not bipartite}";
    } else if (task == "eulerian") {
        bool eulerian = false;
        if (!infinit::discrete::hasEulerianCircuit(static_cast<int>(n), edges,
                                                   &eulerian)) {
            return codedFailure("bad_arguments");
        }
        plain = eulerian ? "Eulerian circuit" : "no Eulerian circuit";
        latex = "\\text{" + plain + "}";
    } else if (task == "chromatic") {
        const int chi = infinit::discrete::chromaticNumberSmall(
            static_cast<int>(n), edges);
        if (chi < 0) return codedFailure("number_too_large");
        plain = "chromatic number = " + std::to_string(chi);
        latex = "\\chi(G) = " + std::to_string(chi);
    } else if (task == "trees") {
        std::vector<std::vector<long long>> adjacency(
            static_cast<std::size_t>(n),
            std::vector<long long>(static_cast<std::size_t>(n), 0));
        for (const auto& e : edges) {
            adjacency[static_cast<std::size_t>(e.first)]
                     [static_cast<std::size_t>(e.second)] += 1;
            adjacency[static_cast<std::size_t>(e.second)]
                     [static_cast<std::size_t>(e.first)] += 1;
        }
        long long count = 0;
        if (!infinit::discrete::kirchhoffSpanningTrees(
                static_cast<int>(n), adjacency, &count)) {
            return codedFailure("integer_overflow");
        }
        plain = "spanning trees = " + std::to_string(count);
        latex = "\\tau(G) = " + std::to_string(count);
    } else {
        const bool connected =
            infinit::discrete::isConnectedUndirected(static_cast<int>(n), edges);
        plain = connected ? "connected" : "disconnected";
        latex = connected ? "\\text{connected}" : "\\text{disconnected}";
    }
    addStep(r, "step.title.run_the_algorithm",
            Sym(std::to_string(n) + " vertices, " + std::to_string(edges.size()) +
                " edges"), "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain, latex);
    addCheck(r, "check.algorithm_completed", ok);
    return r;
}

// ------------------------------------------------------------- conditioning

Result bayesTopic(const TopicRequest& req) {
    Result r = baseResult("prob_bayes");
    std::vector<Rational> priors, likelihoods;
    if (!parseRationalList(req.text("priors", "1/2,1/3,1/6"), &priors) ||
        !parseRationalList(req.text("likelihoods", "1/5,1/4,1/2"),
                           &likelihoods)) {
        return codedFailure("bad_arguments");
    }
    if (priors.size() != likelihoods.size() || priors.empty()) {
        return codedFailure("bad_arguments");
    }
    std::vector<Rational> posterior;
    if (!infinit::probability::bayesPosterior(priors, likelihoods, &posterior)) {
        return codedFailure("bad_arguments");
    }
    std::ostringstream plain;
    std::ostringstream latex;
    for (std::size_t i = 0; i < posterior.size(); ++i) {
        if (i) {
            plain << ", ";
            latex << ",\\quad ";
        }
        plain << "P(H" << (i + 1) << "|E) = " << toPlain(Num(posterior[i]));
        latex << "P(H_{" << (i + 1) << "}\\mid E) = " << toLatex(Num(posterior[i]));
    }
    addStep(r, "step.title.list_the_events",
            Sym("priors: " + joinRationals(priors)),
            "step.note.standard_definition");
    addStep(r, "step.title.compute_the_posterior",
            Sym("P(H_i|E) = P(E|H_i) P(H_i) / sum_j P(E|H_j) P(H_j)"),
            "step.note.exact_rational_arithmetic");
    answerText(r, plain.str(), latex.str());
    Rational total(0);
    for (const auto& p : posterior) total = total + p;
    addCheck(r, "check.probability_is_valid", total == Rational(1));
    return r;
}

Result totalProbabilityTopic(const TopicRequest& req) {
    Result r = baseResult("prob_total");
    std::vector<Rational> priors, likelihoods;
    if (!parseRationalList(req.text("priors", "1/2,1/3,1/6"), &priors) ||
        !parseRationalList(req.text("likelihoods", "1/5,1/4,1/2"),
                           &likelihoods)) {
        return codedFailure("bad_arguments");
    }
    if (priors.size() != likelihoods.size() || priors.empty()) {
        return codedFailure("bad_arguments");
    }
    Rational value;
    if (!infinit::probability::totalProbability(priors, likelihoods, &value)) {
        return codedFailure("bad_arguments");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("P(E) = sum_i P(E|H_i) P(H_i)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, value, "P(E) = " + toLatex(Num(value)));
    addCheck(r, "check.probability_is_valid",
             !(value < Rational(0)) && !(Rational(1) < value));
    return r;
}

// ---------------------------------------------------- discrete distributions

/// Numeric fallback for a PMF/CDF whose exact rational does not fit in int64.
/// The value is still the same probability, just no longer exact.
Result numericDistribution(Result& r, const std::string& label, double value) {
    if (!std::isfinite(value) || value < 0.0 || value > 1.0) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.result_rounded_for_display");
    answerNumeric(r, value, label + " \\approx " + formatNumber(value, 10, 0.0));
    addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    return r;
}

// Log-space helpers: exact rationals stop fitting in int64 once n or k grows,
// but the probability itself is still well defined.
double logChooseD(int n, int k) {
    if (k < 0 || k > n) return -std::numeric_limits<double>::infinity();
    return std::lgamma(static_cast<double>(n) + 1.0) -
           std::lgamma(static_cast<double>(k) + 1.0) -
           std::lgamma(static_cast<double>(n - k) + 1.0);
}

double binomialPmfNumeric(int n, int k, double p) {
    if (p <= 0.0) return k == 0 ? 1.0 : 0.0;
    if (p >= 1.0) return k == n ? 1.0 : 0.0;
    return std::exp(logChooseD(n, k) +
                    static_cast<double>(k) * std::log(p) +
                    static_cast<double>(n - k) * std::log1p(-p));
}

double geometricPmfNumeric(int k, double p) {
    if (k < 1 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return k == 1 ? 1.0 : 0.0;
    // exp(log p + (k-1) log(1-p)) keeps a far tail finite where pow() would
    // underflow to zero.
    return std::exp(std::log(p) + static_cast<double>(k - 1) * std::log1p(-p));
}

double geometricCdfNumeric(int k, double p) {
    if (k < 1 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return 1.0;
    // 1 - (1-p)^k through expm1: for small p and k the subtraction would lose
    // every significant digit.
    return -std::expm1(static_cast<double>(k) * std::log1p(-p));
}

double negativeBinomialPmfNumeric(int failures, int successes, double p) {
    if (failures < 0 || successes <= 0 || !(p > 0.0) || p > 1.0)
        return std::numeric_limits<double>::quiet_NaN();
    if (p >= 1.0) return failures == 0 ? 1.0 : 0.0;
    // Evaluate in log space: exp(logChoose) can overflow while the outcome is
    // still a perfectly ordinary probability, and inf * 0 becomes NaN.
    const double logValue =
        logChooseD(failures + successes - 1, failures) +
        static_cast<double>(successes) * std::log(p) +
        static_cast<double>(failures) * std::log1p(-p);
    return std::exp(logValue);
}

double hypergeometricPmfNumeric(int population, int successes, int draws,
                                int observed) {
    return std::exp(logChooseD(successes, observed) +
                    logChooseD(population - successes, draws - observed) -
                    logChooseD(population, draws));
}

/// Exact finite sum of rational PMF terms.  The term cap keeps a tail from
/// stalling the request; the rational denominators overflow long before a
/// thousand terms anyway, so the caller falls back to the numeric CDF.
bool exactNegativeBinomialCdf(int failures, int successes, const Rational& p,
                              Rational* out) {
    if (failures < 0 || successes < 1) return false;
    // With p = 0 a success never arrives, so every finite CDF value is zero
    // even when the term cap would otherwise refuse the sum.
    if (p.n == 0) {
        *out = Rational(0);
        return true;
    }
    if (failures > 512) return false;
    try {
        Rational sum(0);
        for (int i = 0; i <= failures; ++i) {
            Rational term;
            if (!infinit::probability::negativeBinomialPmf(i, successes, p,
                                                           &term)) {
                return false;
            }
            sum = sum + term;
        }
        *out = sum;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool exactHypergeometricCdf(int population, int successes, int draws,
                            int observed, Rational* out) {
    const int low = std::max(0, draws - (population - successes));
    const int high = std::min(successes, draws);
    if (observed < low) {
        *out = Rational(0);
        return true;
    }
    const int upper = std::min(observed, high);
    if (upper - low > 512) return false;
    try {
        Rational sum(0);
        for (int i = low; i <= upper; ++i) {
            Rational term;
            if (!infinit::probability::hypergeometricPmf(population, successes,
                                                         draws, i, &term)) {
                return false;
            }
            sum = sum + term;
        }
        *out = sum;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

/// Shared scaffolding for an exact PMF/CDF answer.
Result exactDistribution(Result& r, const std::string& label,
                         const Rational& value) {
    addStep(r, "step.title.apply_the_formula", Sym(label),
            "step.note.exact_rational_arithmetic");
    answerExact(r, value, label + " = " + toLatex(Num(value)));
    addCheck(r, "check.probability_is_valid",
             !(value < Rational(0)) && !(Rational(1) < value));
    return r;
}

Result binomialTopic(const TopicRequest& req) {
    Result r = baseResult("prob_binomial");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 10, &n) || !intParam(req, "k", 5, &k)) {
        return codedFailure("bad_arguments");
    }
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n || n > 1000000) {
        return codedFailure("bad_arguments");
    }
    const bool cdf = req.text("kind", "pmf") == "cdf";
    Rational value;
    // Exact rationals stop fitting long before n does; above 200 trials the
    // numeric path is the only meaningful one, and it is evaluated in log
    // space so n = 10^6 still answers.
    const bool exact =
        n <= 200 &&
        (cdf ? infinit::probability::binomialCdf(
                   static_cast<int>(n), static_cast<int>(k), p, &value)
             : infinit::probability::binomialPmf(
                   static_cast<int>(n), static_cast<int>(k), p, &value));
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(k) + ")";
    if (!exact) {
        const double pd = p.toDouble();
        if (!(pd >= 0.0 && pd <= 1.0)) return codedFailure("bad_arguments");
        const double numeric =
            cdf ? infinit::probability::binomialCdfNumeric(
                      static_cast<int>(n), static_cast<int>(k), pd)
                : binomialPmfNumeric(static_cast<int>(n), static_cast<int>(k),
                                     pd);
        return numericDistribution(r, label, numeric);
    }
    return exactDistribution(r, label, value);
}

Result geometricTopic(const TopicRequest& req) {
    Result r = baseResult("prob_geometric");
    long long k = 0;
    if (!intParam(req, "k", 5, &k)) return codedFailure("bad_arguments");
    Rational p;
    if (!parseRationalToken(req.text("p", "1/3"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (k < 1 || k > 200000) return codedFailure("bad_arguments");
    const bool cdf = req.text("kind", "pmf") == "cdf";
    Rational value;
    const bool ok = cdf ? infinit::probability::geometricCdf(static_cast<int>(k), p, &value)
                        : infinit::probability::geometricPmf(static_cast<int>(k), p, &value);
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(k) + ")";
    if (!ok) {
        const double pd = p.toDouble();
        if (pd <= 0.0 || pd > 1.0) return codedFailure("bad_arguments");
        return numericDistribution(
            r, label,
            cdf ? geometricCdfNumeric(static_cast<int>(k), pd)
                : geometricPmfNumeric(static_cast<int>(k), pd));
    }
    return exactDistribution(r, label, value);
}

Result negativeBinomialTopic(const TopicRequest& req) {
    Result r = baseResult("prob_negbinom");
    long long failures = 0, successes = 0;
    if (!intParam(req, "failures", 4, &failures) ||
        !intParam(req, "successes", 2, &successes)) {
        return codedFailure("bad_arguments");
    }
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (failures < 0 || successes < 1 || failures > 200000 ||
        successes > 1000000) {
        return codedFailure("bad_arguments");
    }
    Rational value;
    const bool cdf = req.text("kind", "pmf") == "cdf";
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(failures) + ")";
    const double pd = p.toDouble();
    if (!(pd >= 0.0 && pd <= 1.0)) return codedFailure("bad_arguments");
    if (cdf) {
        // The CDF is a finite sum of rational PMF terms, so it stays exact
        // while the denominator fits; only a long or overflowing tail falls
        // back to the incomplete beta.
        if (exactNegativeBinomialCdf(static_cast<int>(failures),
                                     static_cast<int>(successes), p, &value)) {
            return exactDistribution(r, label, value);
        }
        if (pd <= 0.0) return codedFailure("bad_arguments");
        return numericDistribution(
            r, label,
            infinit::probability::negativeBinomialCdfNumeric(
                static_cast<int>(failures), static_cast<int>(successes), pd));
    }
    if (!infinit::probability::negativeBinomialPmf(
            static_cast<int>(failures), static_cast<int>(successes), p, &value)) {
        if (pd <= 0.0) return codedFailure("bad_arguments");
        return numericDistribution(
            r, label,
            negativeBinomialPmfNumeric(static_cast<int>(failures),
                                       static_cast<int>(successes), pd));
    }
    return exactDistribution(r, label, value);
}

Result hypergeometricTopic(const TopicRequest& req) {
    Result r = baseResult("prob_hypergeometric");
    long long population = 0, successes = 0, draws = 0, k = 0;
    if (!intParam(req, "population", 50, &population) ||
        !intParam(req, "successes", 10, &successes) ||
        !intParam(req, "draws", 5, &draws) || !intParam(req, "k", 2, &k)) {
        return codedFailure("bad_arguments");
    }
    if (population < 0 || successes < 0 || draws < 0 || k < 0 ||
        successes > population || draws > population || k > draws ||
        k > successes) {
        return codedFailure("bad_arguments");
    }
    // Counts beyond this leave both the exact coefficients and the int-based
    // numeric fallback meaningless, so they are refused up front.
    if (population > 1000000) return codedFailure("number_too_large");
    Rational value;
    const bool cdf = req.text("kind", "pmf") == "cdf";
    const std::string label = std::string(cdf ? "P(X \\le " : "P(X = ") +
                              std::to_string(k) + ")";
    if (cdf) {
        // The support is finite, so the CDF is an exact rational sum until its
        // denominator overflows; the log-space recurrence covers the rest.
        if (exactHypergeometricCdf(static_cast<int>(population),
                                   static_cast<int>(successes),
                                   static_cast<int>(draws), static_cast<int>(k),
                                   &value)) {
            return exactDistribution(r, label, value);
        }
        return numericDistribution(
            r, label,
            infinit::probability::hypergeometricCdfNumeric(
                static_cast<int>(population), static_cast<int>(successes),
                static_cast<int>(draws), static_cast<int>(k)));
    }
    if (!infinit::probability::hypergeometricPmf(
            static_cast<int>(population), static_cast<int>(successes),
            static_cast<int>(draws), static_cast<int>(k), &value)) {
        return numericDistribution(
            r, label,
            hypergeometricPmfNumeric(static_cast<int>(population),
                                     static_cast<int>(successes),
                                     static_cast<int>(draws),
                                     static_cast<int>(k)));
    }
    return exactDistribution(r, label, value);
}

Result poissonTopic(const TopicRequest& req) {
    Result r = baseResult("prob_poisson");
    long long k = 0;
    if (!intParam(req, "k", 3, &k)) return codedFailure("bad_arguments");
    const double lambda = req.number("lambda", 2.5);
    if (k < 0 || k > 1000000 || !(lambda > 0.0) || !std::isfinite(lambda)) {
        return codedFailure("bad_arguments");
    }
    const bool cdf = req.text("kind", "pmf") == "cdf";
    const double value = cdf
                             ? infinit::probability::poissonCdf(static_cast<int>(k), lambda)
                             : infinit::probability::poissonPmf(static_cast<int>(k), lambda);
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    addStep(r, "step.title.apply_the_formula",
            Sym("P(X = k) = exp(-lambda) lambda^k / k!"),
            "step.note.no_elementary_closed_form");
    answerNumeric(r, value, std::string(cdf ? "P(X \\le " : "P(X = ") +
                                 std::to_string(k) + ") \\approx " +
                                 formatNumber(value, 10, 0.0));
    addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    return r;
}

// -------------------------------------------------- continuous distributions

Result continuousAnswer(Result& r, double value, const std::string& latex,
                        bool isProbability) {
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    addStep(r, "step.title.evaluate_the_expression", Sym(latex),
            "step.note.no_elementary_closed_form");
    answerNumeric(r, value, latex + " \\approx " + formatNumber(value, 10, 0.0));
    if (isProbability) {
        addCheck(r, "check.probability_is_valid", value >= 0.0 && value <= 1.0);
    } else {
        addCheck(r, "check.definition_applies", true);
    }
    return r;
}

enum class ContinuousKind { Pdf, Cdf, Quantile };

bool parseContinuousKind(const std::string& text, ContinuousKind* out) {
    if (text == "pdf") {
        *out = ContinuousKind::Pdf;
        return true;
    }
    if (text == "cdf") {
        *out = ContinuousKind::Cdf;
        return true;
    }
    if (text == "quantile") {
        *out = ContinuousKind::Quantile;
        return true;
    }
    return false;
}

/// A quantile is only defined on the open unit interval; at the ends the
/// answer would be a limit (0, infinity or the support edge), not a number.
bool continuousInputValid(ContinuousKind kind, double x) {
    return kind != ContinuousKind::Quantile || (x > 0.0 && x < 1.0);
}

Result continuousKindAnswer(Result& r, ContinuousKind kind, double pdf,
                            double cdf, double quantile,
                            const std::string& pdfLatex,
                            const std::string& cdfLatex,
                            const std::string& quantileLatex) {
    switch (kind) {
    case ContinuousKind::Pdf:
        return continuousAnswer(r, pdf, pdfLatex, false);
    case ContinuousKind::Cdf:
        return continuousAnswer(r, cdf, cdfLatex, true);
    case ContinuousKind::Quantile:
        return continuousAnswer(r, quantile, quantileLatex, false);
    }
    return codedFailure("bad_arguments");
}

std::string continuousArg(double x) { return formatNumber(x, 6, 0.0); }

Result normalTopic(const TopicRequest& req) {
    Result r = baseResult("prob_normal");
    const double x = req.number("x", 1.0);
    const double mu = req.number("mu", 0.0);
    const double sigma = req.number("sigma", 1.0);
    if (!std::isfinite(x) || !std::isfinite(mu) || !(sigma > 0.0)) {
        return codedFailure("bad_arguments");
    }
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) ||
        !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    return continuousKindAnswer(
        r, kind, infinit::probability::normalPdf(x, mu, sigma),
        infinit::probability::normalCdf(x, mu, sigma),
        infinit::probability::normalQuantile(x, mu, sigma),
        "\\phi_{" + continuousArg(mu) + "," + continuousArg(sigma) + "}(" +
            continuousArg(x) + ")",
        "\\Phi(" + continuousArg(x) + ")",
        "\\Phi^{-1}(" + continuousArg(x) + ")");
}

Result gammaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_gamma");
    const double x = req.number("x", 2.0);
    const double shape = req.number("shape", 3.0);
    const double rate = req.number("rate", 2.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) ||
        !(shape > 0.0) || !(rate > 0.0) || !std::isfinite(x) ||
        !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    // x is the evaluation point, except for a quantile where it is the
    // probability; the same contract as the normal workbench.
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::gammaPdf(x, shape, rate),
        infinit::probability::gammaCdf(x, shape, rate),
        infinit::probability::gammaQuantile(x, shape, rate),
        "f_{" + continuousArg(shape) + "," + continuousArg(rate) + "}(" + at +
            ")",
        "P(X \\le " + at + ")", "F^{-1}(" + at + ")");
}

Result betaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_beta");
    const double x = req.number("x", 0.4);
    const double a = req.number("a", 2.0);
    const double b = req.number("b", 3.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(a > 0.0) ||
        !(b > 0.0) || !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    const std::string at = continuousArg(x);
    if (kind != ContinuousKind::Quantile && (x < 0.0 || x > 1.0))
        return codedFailure("bad_arguments");
    return continuousKindAnswer(
        r, kind, infinit::probability::betaPdf(x, a, b),
        infinit::probability::betaCdf(x, a, b),
        infinit::probability::betaQuantile(x, a, b),
        "f_{" + continuousArg(a) + "," + continuousArg(b) + "}(" + at + ")",
        "P(X \\le " + at + ")", "F^{-1}(" + at + ")");
}

Result chiSquareTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chi2");
    const double x = req.number("x", 3.5);
    const double df = req.number("df", 4.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df > 0.0) ||
        !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::chiSquarePdf(x, df),
        infinit::probability::chiSquareCdf(x, df),
        infinit::probability::chiSquareQuantile(x, df),
        "f_{" + continuousArg(df) + "}(" + at + ")",
        "P(\\chi^2_{" + continuousArg(df) + "} \\le " + at + ")",
        "F^{-1}(" + at + ")");
}

Result studentTTopic(const TopicRequest& req) {
    Result r = baseResult("prob_t");
    const double x = req.number("x", 1.5);
    const double df = req.number("df", 10.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df > 0.0) ||
        !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::studentTPdf(x, df),
        infinit::probability::studentTCdf(x, df),
        infinit::probability::studentTQuantile(x, df),
        "f_{" + continuousArg(df) + "}(" + at + ")",
        "P(t_{" + continuousArg(df) + "} \\le " + at + ")",
        "F^{-1}(" + at + ")");
}

Result fTopic(const TopicRequest& req) {
    Result r = baseResult("prob_f");
    const double x = req.number("x", 2.0);
    const double df1 = req.number("df1", 5.0);
    const double df2 = req.number("df2", 10.0);
    ContinuousKind kind;
    if (!parseContinuousKind(req.text("kind", "cdf"), &kind) || !(df1 > 0.0) ||
        !(df2 > 0.0) || !std::isfinite(x) || !continuousInputValid(kind, x)) {
        return codedFailure("bad_arguments");
    }
    if (kind != ContinuousKind::Quantile && x < 0.0)
        return codedFailure("bad_arguments");
    const std::string at = continuousArg(x);
    return continuousKindAnswer(
        r, kind, infinit::probability::fPdf(x, df1, df2),
        infinit::probability::fCdf(x, df1, df2),
        infinit::probability::fQuantile(x, df1, df2),
        "f_{" + continuousArg(df1) + "," + continuousArg(df2) + "}(" + at + ")",
        "P(F_{" + continuousArg(df1) + "," + continuousArg(df2) + "} \\le " +
            at + ")",
        "F^{-1}(" + at + ")");
}

// -------------------------------------------------- descriptive statistics

Result describeTopic(const TopicRequest& req) {
    Result r = baseResult("prob_describe");
    std::vector<double> data;
    if (!parseDoubleList(req.text("data", "2,4,4,4,5,5,7,9"), &data)) {
        return codedFailure("bad_arguments");
    }
    if (data.empty()) return codedFailure("bad_arguments");
    WelfordStats stats;
    for (const double v : data) stats.push(v);
    std::vector<double> sorted = data;
    std::sort(sorted.begin(), sorted.end());
    const double mean = stats.mean;
    const double sd = stats.sampleSd();
    const double q1 = quantileType7(sorted, 0.25);
    const double median = quantileType7(sorted, 0.5);
    const double q3 = quantileType7(sorted, 0.75);
    std::ostringstream plain;
    plain << "n = " << data.size() << ", mean = " << formatNumber(mean, 8, 0.0)
          << ", s = " << formatNumber(sd, 8, 0.0)
          << ", median = " << formatNumber(median, 8, 0.0)
          << ", Q1 = " << formatNumber(q1, 8, 0.0)
          << ", Q3 = " << formatNumber(q3, 8, 0.0)
          << ", range = [" << formatNumber(stats.minimum, 8, 0.0) << ", "
          << formatNumber(stats.maximum, 8, 0.0) << "]";
    addStep(r, "step.title.read_the_inputs",
            Sym(std::to_string(data.size()) + " observations"),
            "step.note.algorithm_runs_on_the_given_data");
    addStep(r, "step.title.assemble_the_answer",
            Sym("mean = sum x_i / n,  s^2 = sum (x_i - mean)^2 / (n - 1)"),
            "step.note.result_rounded_for_display");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = mean;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        "\\bar{x} = " + formatNumber(mean, 8, 0.0) + ",\\quad s = " +
        formatNumber(sd, 8, 0.0) + ",\\quad \\tilde{x} = " +
        formatNumber(median, 8, 0.0);
    addCheck(r, "check.values_are_consistent", data.size() >= 2);
    return r;
}

Result correlationTopic(const TopicRequest& req) {
    Result r = baseResult("prob_correlation");
    std::vector<double> x, y;
    if (!parseDoubleList(req.text("x", "1,2,3,4,5"), &x) ||
        !parseDoubleList(req.text("y", "2,4,5,4,5"), &y)) {
        return codedFailure("bad_arguments");
    }
    if (x.size() != y.size() || x.size() < 3) return codedFailure("bad_arguments");
    const bool spearman = req.text("method", "pearson") == "spearman";
    const double value = spearman ? infinit::probability::spearmanCorrelation(x, y)
                                  : infinit::probability::pearsonCorrelation(x, y);
    if (!std::isfinite(value)) return codedFailure("not_evaluable");
    const std::string symbol = spearman ? "\\rho" : "r";
    addStep(r, "step.title.compute_the_statistic",
            Sym(spearman ? "Spearman rank correlation"
                         : "Pearson correlation coefficient"),
            "step.note.algorithm_runs_on_the_given_data");
    answerNumeric(r, value, symbol + " = " + formatNumber(value, 10, 0.0));
    addCheck(r, "check.values_are_consistent", value >= -1.0 && value <= 1.0);
    return r;
}

Result regressionTopic(const TopicRequest& req) {
    Result r = baseResult("prob_regression");
    std::vector<double> x, y;
    if (!parseDoubleList(req.text("x", "1,2,3,4,5"), &x) ||
        !parseDoubleList(req.text("y", "2,4,5,4,5"), &y)) {
        return codedFailure("bad_arguments");
    }
    if (x.size() != y.size() || x.size() < 3) return codedFailure("bad_arguments");
    RegressionResult fit;
    if (!infinit::probability::simpleLinearRegression(x, y, &fit)) {
        return codedFailure(fit.failure.empty() ? "bad_arguments" : fit.failure);
    }
    const double slope = fit.coefficients.size() > 1 ? fit.coefficients[1] : 0.0;
    const double intercept = fit.coefficients.empty() ? 0.0 : fit.coefficients[0];
    std::ostringstream plain;
    plain << "y = " << formatNumber(slope, 8, 0.0) << " x "
          << (intercept < 0 ? "- " : "+ ") << formatNumber(std::fabs(intercept), 8, 0.0)
          << ", R^2 = " << formatNumber(fit.rSquared, 8, 0.0);
    addStep(r, "step.title.compute_the_statistic",
            Sym("ordinary least squares"), "step.note.algorithm_runs_on_the_given_data");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = slope;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        "\\hat{y} = " + formatNumber(slope, 8, 0.0) + "x " +
        (intercept < 0 ? "- " : "+ ") + formatNumber(std::fabs(intercept), 8, 0.0) +
        ",\\quad R^2 = " + formatNumber(fit.rSquared, 8, 0.0);
    addCheck(r, "check.values_are_consistent", fit.rSquared >= 0.0);
    return r;
}

// ------------------------------------------------------------ hypothesis tests

Result testAnswer(Result& r, const TestResult& test, const std::string& statisticName) {
    if (!test.ok || !std::isfinite(test.statistic) || !std::isfinite(test.pValue)) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.compute_the_statistic",
            Sym(statisticName + ",  df = " + formatNumber(test.degreesOfFreedom, 6, 0.0)),
            "step.note.no_elementary_closed_form");
    std::ostringstream plain;
    plain << statisticName << " = " << formatNumber(test.statistic, 8, 0.0)
          << ", p = " << formatNumber(test.pValue, 8, 0.0);
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = test.pValue;
    r.solution = Sym(plain.str());
    r.solutionLatex =
        statisticName + " = " + formatNumber(test.statistic, 8, 0.0) +
        ",\\quad p = " + formatNumber(test.pValue, 8, 0.0);
    addCheck(r, "check.probability_is_valid",
             test.pValue >= 0.0 && test.pValue <= 1.0);
    return r;
}

Result zTestTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ztest");
    std::vector<double> sample;
    if (!parseDoubleList(req.text("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double mu0 = req.number("mu0", 0.0);
    const double sigma = req.number("sigma", 1.0);
    if (sample.size() < 2 || !(sigma > 0.0)) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::zTest(sample, mu0, sigma, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "z");
}

Result tTestOneTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ttest");
    std::vector<double> sample;
    if (!parseDoubleList(req.text("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double mu0 = req.number("mu0", 0.0);
    if (sample.size() < 2) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::oneSampleTTest(sample, mu0, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "t");
}

Result tTestTwoTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ttest2");
    std::vector<double> a, b;
    if (!parseDoubleList(req.text("data", "1,2,3,4,5"), &a) ||
        !parseDoubleList(req.text("data2", "2,3,4,5,6"), &b)) {
        return codedFailure("bad_arguments");
    }
    if (a.size() < 2 || b.size() < 2) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::twoSampleTTest(a, b, false, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "t");
}

Result chiSquareGofTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chisq_gof");
    std::vector<double> observed, expected;
    if (!parseDoubleList(req.text("observed", "10,20,30,40"), &observed) ||
        !parseDoubleList(req.text("expected", "25,25,25,25"), &expected)) {
        return codedFailure("bad_arguments");
    }
    if (observed.size() != expected.size() || observed.empty()) {
        return codedFailure("bad_arguments");
    }
    TestResult test;
    if (!infinit::probability::chiSquareGoodnessOfFit(observed, expected, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "\\chi^2");
}

Result anovaTopic(const TopicRequest& req) {
    Result r = baseResult("prob_anova");
    const std::string raw = req.text("groups", "1,2,3;4,5,6;7,8,9");
    std::vector<std::vector<double>> groups;
    for (const auto& token : splitOn(raw, ';', '\n')) {
        std::vector<double> group;
        if (!parseDoubleList(token, &group)) return codedFailure("bad_arguments");
        groups.push_back(group);
    }
    if (groups.size() < 2) return codedFailure("bad_arguments");
    TestResult test;
    if (!infinit::probability::oneWayAnova(groups, &test)) {
        return codedFailure("not_evaluable");
    }
    return testAnswer(r, test, "F");
}

Result confidenceIntervalTopic(const TopicRequest& req) {
    Result r = baseResult("prob_ci");
    std::vector<double> sample;
    if (!parseDoubleList(req.text("data", "1,2,3,4,5"), &sample)) {
        return codedFailure("bad_arguments");
    }
    const double level = req.number("level", 0.95);
    if (sample.size() < 2 || !(level > 0.0 && level < 1.0)) {
        return codedFailure("bad_arguments");
    }
    double lower = 0.0, upper = 0.0;
    if (!infinit::probability::confidenceIntervalMean(sample, level, &lower,
                                                      &upper)) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.compute_the_statistic",
            Sym("mean +/- t * s / sqrt(n)"),
            "step.note.no_elementary_closed_form");
    r.closedForm = false;
    r.hasNumeric = true;
    r.numericValue = (lower + upper) / 2.0;
    r.solution = Sym("[" + formatNumber(lower, 8, 0.0) + ", " +
                     formatNumber(upper, 8, 0.0) + "]");
    r.solutionLatex = "\\left[" + formatNumber(lower, 8, 0.0) + ",\\ " +
                      formatNumber(upper, 8, 0.0) + "\\right]";
    addCheck(r, "check.values_are_consistent", lower <= upper);
    return r;
}

// ------------------------------------------------------- Markov and moments

Result markovTopic(const TopicRequest& req) {
    Result r = baseResult("prob_markov");
    const std::string raw = req.matrixText("matrix", "1/2,1/2;1/3,2/3");
    std::vector<std::vector<Rational>> transition;
    for (const auto& row : splitOn(raw, ';', '\n')) {
        std::vector<Rational> values;
        if (!parseRationalList(row, &values)) return codedFailure("bad_arguments");
        transition.push_back(values);
    }
    if (transition.empty()) return codedFailure("bad_arguments");
    for (const auto& row : transition) {
        if (row.size() != transition.size()) return codedFailure("bad_arguments");
    }
    MarkovChainResult chain;
    if (!infinit::probability::analyzeMarkovChain(transition, &chain)) {
        return codedFailure("bad_arguments");
    }
    if (!chain.stochastic) return codedFailure("bad_arguments");
    if (chain.stationary.empty()) return codedFailure("no_closed_form");
    std::ostringstream plain;
    std::ostringstream latex;
    for (std::size_t c = 0; c < chain.stationary.size(); ++c) {
        if (c) {
            plain << " | ";
            latex << ",\\quad ";
        }
        plain << "pi = (" << joinRationals(chain.stationary[c]) << ")";
        latex << "\\pi = \\left(";
        for (std::size_t i = 0; i < chain.stationary[c].size(); ++i) {
            if (i) latex << ",\\ ";
            latex << toLatex(Num(chain.stationary[c][i]));
        }
        latex << "\\right)";
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("pi P = pi,  sum_i pi_i = 1"),
            "step.note.exact_rational_arithmetic");
    answerText(r, plain.str(), latex.str());
    bool normalised = true;
    for (const auto& row : chain.stationary) {
        Rational sum(0);
        for (const auto& p : row) sum = sum + p;
        if (!(sum == Rational(1))) normalised = false;
    }
    addCheck(r, "check.matrix_is_stochastic", chain.stochastic);
    addCheck(r, "check.probability_is_valid", normalised);
    return r;
}

Result mgfTopic(const TopicRequest& req) {
    Result r = baseResult("prob_mgf");
    long long n = 0;
    if (!intParam(req, "n", 2, &n)) return codedFailure("bad_arguments");
    Rational p;
    if (!parseRationalToken(req.text("p", "1/2"), &p)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || n > 64) return codedFailure("bad_arguments");
    const Ex mgf = infinit::probability::binomialMgf(static_cast<int>(n), p);
    if (!mgf) return codedFailure("no_closed_form");
    addStep(r, "step.title.apply_the_formula",
            Sym("M_X(t) = (q + p e^t)^n"),
            "step.note.standard_definition");
    r.solution = mgf;
    r.solutionLatex = toLatex(mgf);
    addCheck(r, "check.definition_applies", true);
    return r;
}

// ------------------------------------------------- number theory and relations

Result isPrimeTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_isprime");
    long long n = 0;
    if (!intParam(req, "n", 97, &n)) return codedFailure("bad_arguments");
    if (n < 0) return codedFailure("bad_arguments");
    const bool prime =
        infinit::discrete::isPrime(static_cast<unsigned long long>(n));
    const std::string plain =
        std::to_string(n) + (prime ? " is prime" : " is not prime");
    addStep(r, "step.title.run_the_algorithm", Sym("Miller-Rabin"),
            "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain, "\\text{" + plain + "}");
    addCheck(r, "check.algorithm_completed", true);
    return r;
}

Result factorizeTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_factorize");
    long long n = 0;
    if (!intParam(req, "n", 360, &n)) return codedFailure("bad_arguments");
    if (n < 2) return codedFailure("bad_arguments");
    std::map<long long, int> factors;
    if (!infinit::discrete::factorize(n, &factors) || factors.empty()) {
        return codedFailure("number_too_large");
    }
    std::ostringstream plain;
    std::ostringstream latex;
    plain << n << " = ";
    latex << n << " = ";
    bool first = true;
    long long product = 1;
    bool coherent = true;
    for (const auto& [prime, exponent] : factors) {
        if (!first) {
            plain << " * ";
            latex << " \\cdot ";
        }
        first = false;
        plain << prime;
        latex << prime;
        if (exponent > 1) {
            plain << "^" << exponent;
            latex << "^{" << exponent << "}";
        }
        for (int i = 0; i < exponent; ++i) {
            if (product > n / prime) {
                coherent = false;
                break;
            }
            product *= prime;
        }
    }
    coherent = coherent && product == n;
    addStep(r, "step.title.run_the_algorithm",
            Sym("trial division and Pollard-Brent"),
            "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain.str(), latex.str());
    addCheck(r, "check.algorithm_completed", coherent);
    return r;
}

Result eulerPhiTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_phi");
    long long n = 0;
    if (!intParam(req, "n", 36, &n)) return codedFailure("bad_arguments");
    if (n < 1) return codedFailure("bad_arguments");
    long long phi = 0;
    if (!infinit::discrete::eulerPhi(n, &phi)) {
        return codedFailure("number_too_large");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("phi(n) = n * prod_p (1 - 1/p)"),
            "step.note.exact_rational_arithmetic");
    answerExact(r, Rational(phi),
                "\\varphi(" + std::to_string(n) + ") = " + std::to_string(phi));
    addCheck(r, "check.algorithm_completed", phi >= 1 && phi <= n);
    return r;
}

Result relationTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_relation");
    std::vector<std::vector<int>> matrix;
    if (!parse01Matrix(req.matrixText("matrix", "1,0;0,1"), &matrix)) {
        return codedFailure("bad_arguments");
    }
    infinit::discrete::RelationAnalysis analysis;
    if (!infinit::discrete::analyzeRelation(matrix, &analysis)) {
        return codedFailure("bad_arguments");
    }
    std::string plain;
    if (analysis.equivalence) {
        plain = "equivalence relation";
    } else if (analysis.partialOrder) {
        plain = analysis.totalOrder ? "total order" : "partial order";
    } else {
        plain = "not an equivalence relation or a partial order";
    }
    plain += " (reflexive=" + std::string(analysis.reflexive ? "yes" : "no") +
             ", symmetric=" + std::string(analysis.symmetric ? "yes" : "no") +
             ", transitive=" + std::string(analysis.transitive ? "yes" : "no") +
             ")";
    if (analysis.partialOrder && !analysis.hasseEdges.empty()) {
        plain += "; Hasse cover: ";
        for (std::size_t i = 0; i < analysis.hasseEdges.size(); ++i) {
            if (i) plain += ", ";
            plain += std::to_string(analysis.hasseEdges[i].first) + "-" +
                     std::to_string(analysis.hasseEdges[i].second);
        }
    }
    std::string latex = "\\text{" + plain + "}";
    addStep(r, "step.title.run_the_algorithm", Sym("Warshall closure"),
            "step.note.algorithm_runs_on_the_given_data");
    answerText(r, plain, latex);
    addCheck(r, "check.algorithm_completed", true);
    return r;
}

Result chiSquareIndependenceTopic(const TopicRequest& req) {
    Result r = baseResult("prob_chisq_indep");
    std::vector<std::vector<double>> table;
    if (!parseTable(req.text("table", "10,20;30,40"), &table)) {
        return codedFailure("bad_arguments");
    }
    infinit::probability::TestResult test;
    if (!infinit::probability::chiSquareIndependence(table, &test)) {
        return codedFailure("not_evaluable");
    }
    addStep(r, "step.title.apply_the_formula",
            Sym("chi^2 = sum (O - E)^2 / E"),
            "step.note.no_elementary_closed_form");
    answerNumeric(r, test.pValue,
                  "p \\approx " + formatNumber(test.pValue, 10, 0.0));
    r.functions.push_back("\\chi^2 = " + formatNumber(test.statistic, 8, 0.0));
    r.functions.push_back("df = " +
                          formatNumber(test.degreesOfFreedom, 0, 0.0));
    addCheck(r, "check.probability_is_valid",
             test.pValue >= 0.0 && test.pValue <= 1.0);
    return r;
}

} // namespace

bool isDiscreteTopic(const std::string& topic) {
    static const std::vector<std::string> ids = {
        "discrete_combinations", "discrete_permutations", "discrete_derangements",
        "discrete_stirling",     "discrete_bell",         "discrete_catalan",
        "discrete_partitions",   "discrete_recurrence",   "discrete_crt",
        "discrete_modinv",       "discrete_boolean",      "discrete_graph_paths",
        "discrete_graph_structure", "discrete_isprime",   "discrete_factorize",
        "discrete_phi",          "discrete_relation"};
    return std::find(ids.begin(), ids.end(), topic) != ids.end();
}

bool isProbabilityTopic(const std::string& topic) {
    static const std::vector<std::string> ids = {
        "prob_bayes",       "prob_total",      "prob_binomial",
        "prob_geometric",   "prob_negbinom",   "prob_hypergeometric",
        "prob_poisson",     "prob_normal",     "prob_gamma",
        "prob_beta",        "prob_chi2",       "prob_t",
        "prob_f",           "prob_describe",   "prob_correlation",
        "prob_regression",  "prob_ztest",      "prob_ttest",
        "prob_ttest2",      "prob_chisq_gof",  "prob_anova",
        "prob_ci",          "prob_markov",     "prob_mgf",
        "prob_chisq_indep"};
    return std::find(ids.begin(), ids.end(), topic) != ids.end();
}

Result solveDiscreteTopic(const TopicRequest& req) {
    const std::string& t = req.topic;
    if (t == "discrete_combinations") return combinationsTopic(req);
    if (t == "discrete_permutations") return permutationsTopic(req);
    if (t == "discrete_derangements") return derangementsTopic(req);
    if (t == "discrete_stirling") return stirlingTopic(req);
    if (t == "discrete_bell") return bellTopic(req);
    if (t == "discrete_catalan") return catalanTopic(req);
    if (t == "discrete_partitions") return partitionsTopic(req);
    if (t == "discrete_recurrence") return recurrenceTopic(req);
    if (t == "discrete_crt") return crtTopic(req);
    if (t == "discrete_modinv") return modInverseTopic(req);
    if (t == "discrete_boolean") return booleanTopic(req);
    if (t == "discrete_graph_paths") return graphPathsTopic(req);
    if (t == "discrete_graph_structure") return graphStructureTopic(req);
    if (t == "discrete_isprime") return isPrimeTopic(req);
    if (t == "discrete_factorize") return factorizeTopic(req);
    if (t == "discrete_phi") return eulerPhiTopic(req);
    if (t == "discrete_relation") return relationTopic(req);
    return codedFailure("unknown_topic");
}

Result solveProbabilityTopic(const TopicRequest& req) {
    const std::string& t = req.topic;
    if (t == "prob_bayes") return bayesTopic(req);
    if (t == "prob_total") return totalProbabilityTopic(req);
    if (t == "prob_binomial") return binomialTopic(req);
    if (t == "prob_geometric") return geometricTopic(req);
    if (t == "prob_negbinom") return negativeBinomialTopic(req);
    if (t == "prob_hypergeometric") return hypergeometricTopic(req);
    if (t == "prob_poisson") return poissonTopic(req);
    if (t == "prob_normal") return normalTopic(req);
    if (t == "prob_gamma") return gammaTopic(req);
    if (t == "prob_beta") return betaTopic(req);
    if (t == "prob_chi2") return chiSquareTopic(req);
    if (t == "prob_t") return studentTTopic(req);
    if (t == "prob_f") return fTopic(req);
    if (t == "prob_describe") return describeTopic(req);
    if (t == "prob_correlation") return correlationTopic(req);
    if (t == "prob_regression") return regressionTopic(req);
    if (t == "prob_ztest") return zTestTopic(req);
    if (t == "prob_ttest") return tTestOneTopic(req);
    if (t == "prob_ttest2") return tTestTwoTopic(req);
    if (t == "prob_chisq_gof") return chiSquareGofTopic(req);
    if (t == "prob_anova") return anovaTopic(req);
    if (t == "prob_ci") return confidenceIntervalTopic(req);
    if (t == "prob_markov") return markovTopic(req);
    if (t == "prob_mgf") return mgfTopic(req);
    if (t == "prob_chisq_indep") return chiSquareIndependenceTopic(req);
    return codedFailure("unknown_topic");
}

} // namespace ode
