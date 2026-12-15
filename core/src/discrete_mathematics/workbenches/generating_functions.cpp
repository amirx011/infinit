// Infinit Lab — discrete mathematics and probability workbenches: generating_functions implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

// Fragment of topics_discrete.cpp — generating functions and their sequences.
// Compiled in the same translation unit, so linkage is unchanged.
std::string gfRationalText(const Rational& value) {
    if (value.d == 1) return std::to_string(value.n);
    return std::to_string(value.n) + "/" + std::to_string(value.d);
}

/// Ascending polynomial, with the coefficient of x folded into the variable
/// term: 1 - x - x^2, (1/2)x + x^2, 4.
std::string gfPolynomialText(const std::vector<Rational>& p,
                             const std::string& variable) {
    std::ostringstream out;
    bool first = true;
    for (std::size_t i = 0; i < p.size(); ++i) {
        const Rational& c = p[i];
        if (c.isZero()) continue;
        const bool negative = c.isNeg();
        const Rational magnitude = negative ? Rational(-c.n, c.d) : c;
        if (first) {
            if (negative) out << "-";
        } else {
            out << (negative ? " - " : " + ");
        }
        const bool unit = magnitude.isOne();
        if (!unit || i == 0) {
            if (magnitude.d != 1 && i > 0) out << "(";
            out << gfRationalText(magnitude);
            if (magnitude.d != 1 && i > 0) out << ")";
        }
        if (i == 1) out << variable;
        else if (i > 1) out << variable << "^" << i;
        first = false;
    }
    return first ? "0" : out.str();
}

std::string gfRecurrenceText(const std::vector<Rational>& coefficients) {
    std::ostringstream out;
    out << "a_n = ";
    bool first = true;
    for (std::size_t i = 0; i < coefficients.size(); ++i) {
        const Rational& c = coefficients[i];
        if (c.isZero()) continue;
        const bool negative = c.isNeg();
        const Rational magnitude = negative ? Rational(-c.n, c.d) : c;
        if (first) {
            if (negative) out << "-";
        } else {
            out << (negative ? " - " : " + ");
        }
        if (!magnitude.isOne()) out << gfRationalText(magnitude) << "*";
        out << "a_{n-" << (i + 1) << "}";
        first = false;
    }
    if (first) out << "0";
    return out.str();
}

std::string gfInitialText(const std::vector<Rational>& initial) {
    std::ostringstream out;
    for (std::size_t i = 0; i < initial.size(); ++i) {
        if (i) out << ", ";
        out << "a_" << i << " = " << gfRationalText(initial[i]);
    }
    return out.str();
}

/// First `count` coefficients of P/Q by power-series division; Q(0) must be 1.
std::vector<Rational> gfSeriesCoefficients(const std::vector<Rational>& p,
                                           const std::vector<Rational>& q,
                                           std::size_t count) {
    std::vector<Rational> a;
    a.reserve(count);
    for (std::size_t n = 0; n < count; ++n) {
        Rational value = n < p.size() ? p[n] : Rational(0);
        for (std::size_t i = 1; i < q.size() && i <= n; ++i)
            value = value - q[i] * a[n - i];
        a.push_back(value);
    }
    return a;
}

/// A(x) = sum A_i/(1 - r_i x)^{t_i}, with the coefficients printed first.
void gfPartialFractionText(
    const std::vector<infinit::discrete::PartialFractionTerm>& terms,
    std::string* out) {
    std::ostringstream text;
    text << "A(x) = ";
    if (terms.empty()) {
        text << "0";
        *out = text.str();
        return;
    }
    bool first = true;
    for (const auto& term : terms) {
        const bool negative = term.coefficient.isNeg();
        const Rational magnitude = negative ? Rational(-term.coefficient.n,
                                                       term.coefficient.d)
                                            : term.coefficient;
        if (first) {
            if (negative) text << "-";
        } else {
            text << (negative ? " - " : " + ");
        }
        text << gfRationalText(magnitude) << "/("
             << gfPolynomialText({Rational(1), -term.root}) << ")";
        if (term.power > 1) text << "^" << term.power;
        first = false;
    }
    *out = text.str();
}

Result genfuncTopic(const TopicRequest& req) {
    const std::string task = trimCopy(req.text("task", "recurrence"));
    if (task != "recurrence" && task != "rational" && task != "convolution")
        return codedFailure("bad_arguments");

    Result r = baseResult("discrete_genfunc");
    auto strictIndex = [&](long long fallback, long long* out) {
        const std::string text = trimCopy(req.text("index", ""));
        if (text.empty()) {
            *out = fallback;
            return true;
        }
        return parseExactInteger(text, out);
    };
    try {
        if (task == "convolution") {
            const std::string kind = trimCopy(req.text("kind", "ogf"));
            if (kind != "ogf" && kind != "egf")
                return codedFailure("bad_arguments");
            std::vector<Rational> first, second;
            if (!parseRationalList(req.listText("seq", "1,1,1"), &first) ||
                !parseRationalList(req.listText("seq2", "1,1"), &second))
                return codedFailure("bad_arguments");
            if (first.empty() || second.empty())
                return codedFailure("bad_arguments");
            if (first.size() > 10 || second.size() > 10)
                return codedFailure("number_too_large");

            // Ordinary convolution reads coefficients of A(x)B(x); exponential
            // convolution reads n! [x^n] of the same product written with
            // a_k/k! and b_j/j!.
            std::vector<Rational> left = first, right = second;
            if (kind == "egf") {
                Rational factorial(1);
                for (std::size_t i = 0; i < left.size(); ++i) {
                    if (i > 0) factorial = factorial * Rational(
                                                    static_cast<long long>(i));
                    left[i] = left[i] / factorial;
                }
                factorial = Rational(1);
                for (std::size_t i = 0; i < right.size(); ++i) {
                    if (i > 0) factorial = factorial * Rational(
                                                    static_cast<long long>(i));
                    right[i] = right[i] / factorial;
                }
            }
            std::vector<Rational> product(
                left.size() + right.size() - 1, Rational(0));
            for (std::size_t i = 0; i < left.size(); ++i)
                for (std::size_t j = 0; j < right.size(); ++j)
                    product[i + j] = product[i + j] + left[i] * right[j];
            if (kind == "egf") {
                Rational factorial(1);
                for (std::size_t n = 0; n < product.size(); ++n) {
                    if (n > 0) factorial = factorial * Rational(
                                                  static_cast<long long>(n));
                    product[n] = product[n] * factorial;
                }
            }

            addStep(r, "step.title.read_the_inputs",
                    Sym("A(x) = " + gfPolynomialText(left) +
                        ",  B(x) = " + gfPolynomialText(right)),
                    "step.note.discrete_genfunc_convolution");
            const std::string rule =
                kind == "ogf" ? "c_n = sum_k a_k b_{n-k}"
                              : "c_n = sum_k C(n,k) a_k b_{n-k}";
            addStep(r, "step.title.discrete_genfunc_convolution_rule",
                    Sym(rule), "step.note.discrete_genfunc_convolution");

            std::ostringstream coefficients;
            coefficients << "c_0..c_" << (product.size() - 1) << " = ";
            for (std::size_t n = 0; n < product.size(); ++n) {
                if (n) coefficients << ", ";
                coefficients << gfRationalText(product[n]);
            }
            addStep(r, "step.title.discrete_genfunc_convolution_coefficients",
                    Sym(coefficients.str()),
                    "step.note.discrete_genfunc_convolution");

            // Independent check: the stated coefficient equals the direct sum
            // over every admissible split of n.
            bool consistent = true;
            for (std::size_t n = 0; n < product.size() && consistent; ++n) {
                Rational direct(0);
                for (std::size_t k = 0; k < first.size() && k <= n; ++k) {
                    const std::size_t j = n - k;
                    if (j >= second.size()) continue;
                    Rational weight(1);
                    if (kind == "egf") {
                        long long binomial = 0;
                        if (!infinit::discrete::safeBinomial(
                                static_cast<long long>(n),
                                static_cast<long long>(k), &binomial)) {
                            consistent = false;
                            break;
                        }
                        weight = Rational(binomial);
                    }
                    direct = direct + weight * first[k] * second[j];
                }
                if (!(direct == product[n])) consistent = false;
            }
            addCheck(r, "check.discrete_genfunc_convolution", consistent);
            answerText(r, coefficients.str(), coefficients.str());
            return r;
        }

        std::vector<Rational> p, q, coefficients, initial;
        if (task == "recurrence") {
            if (!parseRationalList(req.listText("coeffs", "1,1"), &coefficients) ||
                !parseRationalList(req.listText("initials", "0,1"), &initial))
                return codedFailure("bad_arguments");
            if (coefficients.empty() || coefficients.size() != initial.size())
                return codedFailure("bad_arguments");
            if (coefficients.size() > 8) return codedFailure("number_too_large");
            if (!infinit::discrete::recurrenceGeneratingFunction(
                    coefficients, initial, &p, &q))
                return codedFailure("bad_arguments");
        } else {
            if (!parseRationalList(req.listText("num", "1"), &p) ||
                !parseRationalList(req.listText("den", "1,-3,2"), &q))
                return codedFailure("bad_arguments");
            if (q.empty() || q[0].isZero()) return codedFailure("bad_arguments");
            const Rational scale = q[0];
            if (!scale.isOne()) {
                for (auto& c : p) c = c / scale;
                for (auto& c : q) c = c / scale;
            }
            while (p.size() > 1 && p.back().isZero()) p.pop_back();
            while (q.size() > 1 && q.back().isZero()) q.pop_back();
            if (q.size() < 2 || p.size() >= q.size())
                return codedFailure("bad_arguments");
            const std::size_t order = q.size() - 1;
            if (order > 8) return codedFailure("number_too_large");
            coefficients.assign(order, Rational(0));
            for (std::size_t i = 0; i < order; ++i)
                coefficients[i] = -q[i + 1];
            // The recurrence starts at n = order, so the initial values are
            // simply the first `order` coefficients of the series.
            initial = gfSeriesCoefficients(p, q, order);
        }

        long long index = 0;
        if (!strictIndex(10, &index) || index < 0)
            return codedFailure("bad_arguments");
        if (index > 1000000) return codedFailure("number_too_large");

        addStep(r, "step.title.read_the_inputs",
                Sym(gfRecurrenceText(coefficients) + ",  " +
                    gfInitialText(initial)),
                "step.note.standard_definition");
        addStep(r, "step.title.discrete_genfunc_equation",
                Sym("A(x) = (" + gfPolynomialText(p) + ")/(" +
                    gfPolynomialText(q) + ")"),
                "step.note.discrete_genfunc_equation");

        std::vector<infinit::discrete::PartialFractionTerm> fractions;
        std::string fractionText;
        if (infinit::discrete::partialFractionDecomposition(p, q, &fractions)) {
            gfPartialFractionText(fractions, &fractionText);
            addStep(r, "step.title.discrete_genfunc_partial_fraction",
                    Sym(fractionText),
                    "step.note.discrete_genfunc_partial_fraction");
        }

        const auto form =
            infinit::discrete::solveLinearRecurrence(coefficients, initial);
        if (form.ok) {
            addStep(r, "step.title.discrete_genfunc_closed_form",
                    Sym("a_n = " + form.plain),
                    "step.note.discrete_genfunc_closed_form");
        } else {
            r.warnings.push_back("warning.discrete_genfunc_no_closed_form");
        }

        Rational value;
        if (!infinit::discrete::linearRecurrenceNth(
                coefficients, initial, static_cast<unsigned long long>(index),
                &value))
            return codedFailure("integer_overflow");
        addStep(r, "step.title.discrete_genfunc_coefficient",
                Sym("[x^" + std::to_string(index) + "] A(x) = " +
                    gfRationalText(value)),
                "step.note.discrete_genfunc_coefficient");

        // The series of P/Q must reproduce the seeds, and the recurrence must
        // reproduce the series beyond them.
        const std::size_t order = coefficients.size();
        const std::size_t probe = order + 4;
        const auto series = gfSeriesCoefficients(p, q, probe);
        bool seriesConsistent = true;
        for (std::size_t i = 0; i < order; ++i)
            if (!(series[i] == initial[i])) seriesConsistent = false;
        for (std::size_t n = order; n < probe && seriesConsistent; ++n) {
            Rational fromRecurrence(0);
            for (std::size_t i = 0; i < order; ++i)
                fromRecurrence =
                    fromRecurrence + coefficients[i] * series[n - 1 - i];
            if (!(fromRecurrence == series[n])) seriesConsistent = false;
        }
        addCheck(r, "check.discrete_genfunc_series", seriesConsistent);

        bool recurrenceConsistent = true;
        if (index < static_cast<long long>(order)) {
            recurrenceConsistent = value == initial[static_cast<std::size_t>(
                                                index)];
        } else {
            Rational expected(0);
            for (std::size_t i = 0; i < order && recurrenceConsistent; ++i) {
                Rational previous;
                if (!infinit::discrete::linearRecurrenceNth(
                        coefficients, initial,
                        static_cast<unsigned long long>(index - 1 -
                                                        static_cast<long long>(i)),
                        &previous)) {
                    recurrenceConsistent = false;
                    break;
                }
                expected = expected + coefficients[i] * previous;
            }
            recurrenceConsistent = expected == value;
        }
        addCheck(r, "check.discrete_genfunc_recurrence", recurrenceConsistent);

        if (form.ok && index <= 60) {
            bool evaluated = false;
            const double at = evalReal(
                form.expression, {{"n", static_cast<double>(index)}}, &evaluated);
            const double want = value.toDouble();
            if (evaluated && std::isfinite(at) && std::isfinite(want)) {
                const bool agrees =
                    std::fabs(at - want) <= 1e-9 * std::max(1.0, std::fabs(want));
                addCheck(r, "check.discrete_genfunc_closed_form", agrees);
            }
        }

        answerExact(r, value,
                    "a_{" + std::to_string(index) + "} = " +
                        toPlain(Num(value)));
        return r;
    } catch (const std::exception&) {
        return codedFailure("integer_overflow");
    }
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
