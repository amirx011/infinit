// Infinit Lab — discrete mathematics and probability workbenches: divide_conquer implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// Divide-and-conquer recurrences T(n) = sum a_i T(b_i n) + n^p log^k n.
//
// The classic Master theorem is the single-term case with b = 1/shrink; the
// Akra–Bazzi exponent equation sum a_i b_i^{p*} = 1 covers several shrinking
// subproblems.  Both answers are growth classes, so they are reported as a
// Theta class rather than an exact term, and the exponent equation is checked
// independently of the case selection.
std::string decimalText(double value) {
    std::ostringstream out;
    out << std::setprecision(6) << value;
    return out.str();
}

std::string exponentText(double value) {
    const double rounded = std::round(value);
    if (std::fabs(value - rounded) <= 1e-9 * std::max(1.0, std::fabs(value)))
        return std::to_string(static_cast<long long>(rounded));
    return decimalText(value);
}

bool isIntegerText(const std::string& text) {
    if (text.empty()) return false;
    for (char ch : text)
        if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
    return true;
}

std::string powerPlain(const std::string& exponent) {
    if (exponent == "0") return "1";
    if (exponent == "1") return "n";
    if (isIntegerText(exponent)) return "n^" + exponent;
    return "n^(" + exponent + ")";
}

std::string powerLatex(const std::string& exponent) {
    if (exponent == "0") return "1";
    if (exponent == "1") return "n";
    return "n^{" + exponent + "}";
}

std::string logPlainBody(int power) {
    if (power <= 0) return "";
    if (power == 1) return "log n";
    return "log^" + std::to_string(power) + " n";
}

std::string logLatexBody(int power) {
    if (power <= 0) return "";
    if (power == 1) return "\\log n";
    return "\\log^{" + std::to_string(power) + "} n";
}

// A growth class with exponent zero is a logarithm (or a constant), so the
// bare "1" must not appear in front of it.
std::string growthPlain(const std::string& exponent, int logPower) {
    std::string body;
    if (exponent != "0") body = powerPlain(exponent);
    const std::string logs = logPlainBody(logPower);
    if (!logs.empty()) {
        if (!body.empty()) body += " ";
        body += logs;
    }
    if (body.empty()) body = "1";
    return "\xce\x98(" + body + ")";
}

std::string growthLatex(const std::string& exponent, int logPower) {
    std::string body;
    if (exponent != "0") body = powerLatex(exponent);
    const std::string logs = logLatexBody(logPower);
    if (!logs.empty()) {
        if (!body.empty()) body += " ";
        body += logs;
    }
    if (body.empty()) body = "1";
    return "\\Theta\\left(" + body + "\\right)";
}

// 1 when the polynomial part is smaller than the watershed, 2 when it matches
// (one extra logarithm), 3 when it dominates.
int growthCase(double p, double star) {
    const double scale = std::max(1.0, std::max(std::fabs(p), std::fabs(star)));
    const double epsilon = 1e-9 * scale;
    if (p < star - epsilon) return 1;
    if (p > star + epsilon) return 3;
    return 2;
}

bool parseSingleInteger(const std::string& text, long long minimum,
                        long long* out) {
    std::vector<Rational> values;
    if (!parseRationalList(text.empty() ? "2" : text, &values) ||
        values.size() != 1 || values[0].d != 1)
        return false;
    if (values[0].n < minimum) return false;
    *out = values[0].n;
    return true;
}

std::string rationalText(const Rational& value) {
    return toPlain(Num(value));
}

// T(b n) written as an ordinary divide-and-conquer subproblem: T(n/2),
// T(2 n/3), and so on.
std::string subproblemPlain(const Rational& shrink) {
    if (shrink.d == 1) return "T(n/" + std::to_string(shrink.n) + ")";
    if (shrink.n == 1) return "T(n/" + std::to_string(shrink.d) + ")";
    return "T(" + std::to_string(shrink.n) + " n/" +
           std::to_string(shrink.d) + ")";
}

GrowthSample sampleMasterGrowth(long long a, long long b, const Rational& p,
                                int logPower, int theoremCase, double star) {
    GrowthSample sample;
    std::vector<double> terms{1.0};
    double value = 1.0;
    for (int m = 1; m <= 14; ++m) {
        const double n = std::pow(static_cast<double>(b), m);
        double forcing = std::pow(n, p.toDouble());
        if (logPower > 0)
            forcing *= std::pow(std::log(n), static_cast<double>(logPower));
        value = static_cast<double>(a) * value + forcing;
        if (!std::isfinite(value)) return sample;
        terms.push_back(value);
    }
    auto predicted = [&](int m) {
        const double n = std::pow(static_cast<double>(b), m);
        const double exponent =
            theoremCase == 1 ? star : p.toDouble();
        double denominator = std::pow(n, exponent);
        if (theoremCase == 2)
            denominator *= std::pow(static_cast<double>(m), logPower + 1);
        else if (theoremCase == 3)
            denominator *= std::pow(static_cast<double>(m), logPower);
        return denominator;
    };
    int compared = 0;
    bool stable = true;
    for (int m = 12; m <= 14; ++m) {
        const double previous = predicted(m - 1);
        const double current = predicted(m);
        if (!std::isfinite(previous) || !std::isfinite(current) ||
            previous == 0.0 || current == 0.0)
            continue;
        const double ratio =
            (terms[static_cast<std::size_t>(m)] / current) /
            (terms[static_cast<std::size_t>(m - 1)] / previous);
        if (!std::isfinite(ratio)) continue;
        ++compared;
        if (std::fabs(ratio - 1.0) > 0.25) stable = false;
    }
    sample.available = compared == 3;
    sample.stable = stable;
    return sample;
}

GrowthSample sampleAkraGrowth(const std::vector<long long>& coefficients,
                              const std::vector<Rational>& shrink,
                              const Rational& p, int logPower, int theoremCase,
                              double star) {
    GrowthSample sample;
    long long nodes = 0;
    bool capped = false;
    const double pValue = p.toDouble();
    std::function<double(double, int)> value = [&](double n, int depth) {
        if (n <= 1.0) return 1.0;
        if (++nodes > 400000 || depth > 60) {
            capped = true;
            return 1.0;
        }
        double total = 0.0;
        for (std::size_t i = 0; i < coefficients.size(); ++i)
            total += static_cast<double>(coefficients[i]) *
                     value(n * shrink[i].toDouble(), depth + 1);
        double forcing = std::pow(n, pValue);
        if (logPower > 0)
            forcing *= std::pow(std::log(n), static_cast<double>(logPower));
        return total + forcing;
    };
    const double sizes[] = {512.0, 1024.0, 2048.0};
    std::vector<double> ratios;
    for (double n : sizes) {
        const double total = value(n, 0);
        if (capped || !std::isfinite(total)) return sample;
        const double exponent = theoremCase == 1 ? star : pValue;
        double denominator = std::pow(n, exponent);
        if (theoremCase == 2)
            denominator *= std::pow(std::log(n), logPower + 1);
        else if (theoremCase == 3)
            denominator *= std::pow(std::log(n), logPower);
        if (!(denominator > 0.0) || !std::isfinite(denominator))
            return sample;
        ratios.push_back(total / denominator);
    }
    sample.available = true;
    sample.stable = std::fabs(ratios[1] / ratios[0] - 1.0) <= 0.25 &&
                    std::fabs(ratios[2] / ratios[1] - 1.0) <= 0.25;
    return sample;
}

void addGrowthAnswer(Result& r, int theoremCase, const std::string& exponent,
                     int logPower, const std::string& comparison) {
    addStep(r, "step.title.recurrence_case", Sym(growthPlain(exponent, logPower)),
            "step.note.recurrence_growth_case");
    answerText(r, "T(n) = " + growthPlain(exponent, logPower),
               "T(n) = " + growthLatex(exponent, logPower));
    r.functions.push_back("case = " + std::to_string(theoremCase));
    r.functions.push_back("comparison = " + comparison);
    r.functions.push_back("growth = " + growthPlain(exponent, logPower));
}

Result masterTheoremTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_recurrence");
    long long a = 0, b = 0, logPower = 0;
    if (!parseSingleInteger(req.listText("a", "2"), 1, &a) ||
        !parseSingleInteger(req.listText("b", "2"), 2, &b))
        return codedFailure("bad_arguments");
    if (a > 1000000 || b > 1000000) return codedFailure("number_too_large");
    Rational p;
    if (!parseRationalToken(req.text("p", "1"), &p) ||
        p < Rational(-100) || Rational(100) < p)
        return codedFailure("bad_arguments");
    if (!intParam(req, "log_power", 0, &logPower) || logPower < 0 ||
        logPower > 6)
        return codedFailure("bad_arguments");

    // log_b(a), exact when a is a power of b.
    double star = 0.0;
    bool exact = false;
    long long exactValue = 0;
    long long power = 1;
    for (long long exponent = 0; exponent <= 63; ++exponent) {
        if (power == a) {
            exact = true;
            exactValue = exponent;
            star = static_cast<double>(exponent);
            break;
        }
        if (power > a / b) break;
        power *= b;
    }
    if (!exact) star = std::log(static_cast<double>(a)) / std::log(static_cast<double>(b));

    const int theoremCase = growthCase(p.toDouble(), star);
    const std::string starText = exact ? std::to_string(exactValue)
                                       : decimalText(star);
    const std::string pText = rationalText(p);
    const std::string logarithm = logPower == 1
                                      ? " log n"
                                      : (logPower > 1
                                             ? " log^" + std::to_string(logPower) + " n"
                                             : "");

    addStep(r, "step.title.read_the_inputs",
            Sym("T(n) = " + std::to_string(a) + " T(n/" + std::to_string(b) +
                ") + " + powerPlain(pText) + logarithm),
            "step.note.standard_definition");
    addStep(r, "step.title.recurrence_divide_and_conquer",
            Sym("log_" + std::to_string(b) + "(" + std::to_string(a) +
                ") = " + starText + ",  p = " + pText),
            "step.note.recurrence_master_compare");

    std::string exponent;
    int growthLog = 0;
    if (theoremCase == 1) {
        exponent = starText;
    } else if (theoremCase == 2) {
        exponent = pText;
        growthLog = logPower + 1;
    } else {
        exponent = pText;
        growthLog = logPower;
    }
    addGrowthAnswer(r, theoremCase, exponent, growthLog,
                    "p " + std::string(theoremCase == 1 ? "<" : theoremCase == 3 ? ">" : "=") +
                        " log_b(a)");

    const double lhs = std::pow(static_cast<double>(b), star);
    const bool exponentOk =
        std::fabs(lhs - static_cast<double>(a)) <=
        1e-9 * std::max(1.0, static_cast<double>(a));
    addCheck(r, "check.recurrence_master_exponent", exponentOk, "", "",
             "b^log_b(a) = a");
    if (theoremCase == 3) {
        const double regularity =
            static_cast<double>(a) / std::pow(static_cast<double>(b), p.toDouble());
        addCheck(r, "check.recurrence_master_regularity",
                 std::isfinite(regularity) && regularity < 1.0, "", "",
                 "a / b^p < 1");
    }
    const GrowthSample sample =
        sampleMasterGrowth(a, b, p, static_cast<int>(logPower), theoremCase, star);
    if (sample.available)
        addCheck(r, "check.recurrence_master_growth", sample.stable, "", "",
                 "T(b^m) / predicted(m) is stable");
    return r;
}

Result akraBazziTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_recurrence");
    std::vector<Rational> coefficientText, shrink;
    if (!parseRationalList(req.listText("a", "2"), &coefficientText) ||
        !parseRationalList(req.listText("b", "1/2"), &shrink) ||
        coefficientText.empty() || coefficientText.size() != shrink.size() ||
        coefficientText.size() > 6)
        return codedFailure("bad_arguments");
    std::vector<long long> coefficients;
    for (const Rational& value : coefficientText) {
        if (value.d != 1 || value.n < 1 || value.n > 1000000)
            return codedFailure("bad_arguments");
        coefficients.push_back(value.n);
    }
    for (const Rational& value : shrink)
        if (!(Rational(0) < value) || !(value < Rational(999, 1000)))
            return codedFailure("bad_arguments");
    Rational p;
    if (!parseRationalToken(req.text("p", "1"), &p) ||
        p < Rational(-100) || Rational(100) < p)
        return codedFailure("bad_arguments");
    long long logPower = 0;
    if (!intParam(req, "log_power", 0, &logPower) || logPower < 0 ||
        logPower > 6)
        return codedFailure("bad_arguments");

    auto sumAt = [&](double exponent) {
        double total = 0.0;
        for (std::size_t i = 0; i < coefficients.size(); ++i)
            total += static_cast<double>(coefficients[i]) *
                     std::pow(shrink[i].toDouble(), exponent);
        return total;
    };
    // sum a_i b_i^p is decreasing, and sum a_i >= 1 puts the root in [0, hi].
    double low = 0.0, high = 100000.0;
    if (!(sumAt(low) >= 1.0) || !(sumAt(high) < 1.0))
        return codedFailure("number_too_large");
    for (int iteration = 0; iteration < 120; ++iteration) {
        const double middle = 0.5 * (low + high);
        if (sumAt(middle) >= 1.0)
            low = middle;
        else
            high = middle;
    }
    const double star = 0.5 * (low + high);
    const int theoremCase = growthCase(p.toDouble(), star);
    const std::string starText = exponentText(star);
    const std::string pText = rationalText(p);
    std::ostringstream relation;
    relation << "T(n) = ";
    for (std::size_t i = 0; i < coefficients.size(); ++i) {
        if (i) relation << " + ";
        if (coefficients[i] != 1) relation << coefficients[i] << " ";
        relation << subproblemPlain(shrink[i]);
    }
    relation << " + " << powerPlain(pText)
             << (logPower == 1 ? " log n"
                               : (logPower > 1
                                      ? " log^" + std::to_string(logPower) + " n"
                                      : ""));
    addStep(r, "step.title.read_the_inputs", Sym(relation.str()),
            "step.note.standard_definition");
    addStep(r, "step.title.recurrence_divide_and_conquer",
            Sym("sum a_i b_i^p = 1  =>  p* = " + starText + ",  p = " + pText),
            "step.note.recurrence_akra_equation");

    std::string exponent;
    int growthLog = 0;
    if (theoremCase == 1) {
        exponent = starText;
    } else if (theoremCase == 2) {
        exponent = pText;
        growthLog = logPower + 1;
    } else {
        exponent = pText;
        growthLog = logPower;
    }
    addGrowthAnswer(r, theoremCase, exponent, growthLog,
                    "p " + std::string(theoremCase == 1 ? "<" : theoremCase == 3 ? ">" : "=") +
                        " p*");

    const bool exponentOk = std::fabs(sumAt(star) - 1.0) <= 1e-9;
    addCheck(r, "check.recurrence_akra_exponent", exponentOk, "", "",
             "sum a_i b_i^{p*} = 1");
    const GrowthSample sample =
        sampleAkraGrowth(coefficients, shrink, p, static_cast<int>(logPower),
                         theoremCase, star);
    if (sample.available)
        addCheck(r, "check.recurrence_akra_growth", sample.stable, "", "",
                 "T(n) / predicted(n) is stable");
    else
        r.warnings.push_back("warning.recurrence_akra_numeric_skipped");
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
