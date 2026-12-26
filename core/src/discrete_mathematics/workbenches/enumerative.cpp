// infinit — discrete mathematics and probability workbenches: enumerative implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/discrete_probability/internal.hpp"

namespace ode {

using namespace topics_discrete_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_discrete_detail {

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

// One row of the Stirling recurrence.  `first` selects the first kind,
// `unsignedKind` its absolute (cycle-number) convention; `columns` is k.
bool stirlingRows(long long n, long long columns, bool first,
                  bool unsignedKind,
                  std::vector<std::vector<long long>>* table) {
    if (!table || n < 0 || columns < 0) return false;
    const long long limit = std::numeric_limits<long long>::max();
    table->assign(1, std::vector<long long>(
                         static_cast<std::size_t>(columns + 1), 0));
    (*table)[0][0] = 1;
    for (long long i = 1; i <= n; ++i) {
        std::vector<long long> row(static_cast<std::size_t>(columns + 1), 0);
        const long long width = std::min(i, columns);
        for (long long j = 0; j <= width; ++j) {
            const long long previous =
                (*table)[static_cast<std::size_t>(i - 1)]
                        [static_cast<std::size_t>(j)];
            const long long diagonal =
                j > 0 ? (*table)[static_cast<std::size_t>(i - 1)]
                               [static_cast<std::size_t>(j - 1)]
                      : 0;
            long long value = 0;
            bool overflow = false;
            if (first) {
                long long shifted = 0;
                if (mulOverflows(i - 1, previous, &shifted)) {
                    overflow = true;
                } else {
                    overflow = unsignedKind
                                   ? addOverflows(diagonal, shifted, &value)
                                   : subOverflows(diagonal, shifted, &value);
                }
            } else {
                long long product = 0;
                if (mulOverflows(j, previous, &product)) {
                    overflow = true;
                } else {
                    overflow = addOverflows(diagonal, product, &value);
                }
            }
            if (overflow) return false;
            if (value > limit || value < -limit) return false;
            row[static_cast<std::size_t>(j)] = value;
        }
        table->push_back(row);
    }
    return true;
}

Result stirlingTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_stirling");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 6, &n) || !intParam(req, "k", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || k < 0 || k > n) return codedFailure("bad_arguments");
    const std::string kind = req.text("kind", "second");
    if (kind != "second" && kind != "first" && kind != "first_unsigned") {
        return codedFailure("bad_arguments");
    }
    const bool first = kind != "second";
    const bool unsignedKind = kind == "first_unsigned";
    long long signedValue = 0;
    const bool ok = first
                        ? infinit::discrete::stirlingFirstKind(n, k, &signedValue)
                        : infinit::discrete::stirlingSecondKind(n, k, &signedValue);
    if (!ok) return codedFailure("integer_overflow");
    if (unsignedKind && signedValue == std::numeric_limits<long long>::min()) {
        return codedFailure("integer_overflow");
    }
    const long long value =
        unsignedKind && signedValue < 0 ? -signedValue : signedValue;
    const char* symbol = first ? (unsignedKind ? "c" : "s") : "S";
    const std::string recurrence =
        first ? (unsignedKind
                     ? "c(n,k) = c(n-1,k-1) + (n-1) c(n-1,k)"
                     : "s(n,k) = s(n-1,k-1) - (n-1) s(n-1,k)")
              : "S(n,k) = S(n-1,k-1) + k S(n-1,k)";
    addStep(r, "step.title.read_the_inputs", Sym(recurrence),
            "step.note.standard_definition");
    addStep(r, "step.title.apply_the_formula",
            Sym(std::string(symbol) + "(" + std::to_string(n) + ", " +
                std::to_string(k) + ") = " + std::to_string(value)),
            "step.note.standard_definition");

    // The recurrence table is a teaching aid, so it is bounded: a huge n with
    // a wide k would print thousands of cells.  The answer itself is always
    // computed with the library routine.
    const bool tableFeasible = n <= 200 && k <= 60;
    std::vector<std::vector<long long>> table;
    bool tableOk = tableFeasible && stirlingRows(n, k, first, unsignedKind, &table);
    if (tableOk) {
        const std::size_t firstRow =
            n <= 12 ? 0 : static_cast<std::size_t>(n - 2);
        for (std::size_t i = firstRow; i < table.size(); ++i) {
            const long long width =
                std::min(static_cast<long long>(i), k);
            std::string row = std::string(symbol) + "(" + std::to_string(i) +
                              ", 0.." + std::to_string(width) + ") =";
            for (long long j = 0; j <= width; ++j) {
                row += (j ? ", " : " ") +
                       std::to_string(table[i][static_cast<std::size_t>(j)]);
            }
            r.functions.push_back(row);
        }
    } else {
        r.functions.push_back(
            "recurrence table omitted: values do not fit in 64 bits");
    }

    // Independent recurrence check from the adjacent library values.
    bool recurrenceOk = false;
    if (n == 0) {
        recurrenceOk = k == 0 && value == 1;
    } else if (k == 0) {
        recurrenceOk = value == 0;
    } else {
        long long diagonal = 0, previous = 0;
        const bool diagonalOk =
            first ? infinit::discrete::stirlingFirstKind(n - 1, k - 1, &diagonal)
                  : infinit::discrete::stirlingSecondKind(n - 1, k - 1,
                                                          &diagonal);
        const bool previousOk =
            first ? infinit::discrete::stirlingFirstKind(n - 1, k, &previous)
                  : infinit::discrete::stirlingSecondKind(n - 1, k, &previous);
        if (diagonalOk && previousOk) {
            long long expected = 0;
            bool computed = false;
            if (first) {
                long long shifted = 0;
                if (!mulOverflows(n - 1, previous, &shifted) &&
                    !subOverflows(diagonal, shifted, &expected)) {
                    computed = true;
                }
            } else {
                long long term = 0;
                if (!mulOverflows(k, previous, &term) &&
                    !addOverflows(diagonal, term, &expected)) {
                    computed = true;
                }
            }
            if (computed) {
                if (unsignedKind) {
                    if (expected != std::numeric_limits<long long>::min()) {
                        const long long magnitude =
                            expected < 0 ? -expected : expected;
                        recurrenceOk = magnitude == value;
                    }
                } else {
                    recurrenceOk = expected == value;
                }
            }
        }
    }
    addCheck(r, "check.discrete_stirling_recurrence", recurrenceOk, "", "",
             recurrence);
    addCheck(r, "check.definition_applies", true);

    // Factorial identity: (x)_n = sum_k s(n,k) x^k for the signed first kind,
    // the rising factorial for the unsigned one, and x^n = sum_k S(n,k) (x)_k
    // for the second kind.  The expansion is kept bounded for the small n
    // where every multiplication is checked instead of wrapping.
    if (n <= 12) {
        std::vector<long long> falling = {1};
        bool coefficientsFit = true;
        auto multiplyLinear = [&](long long root) {
            if (!coefficientsFit) return;
            std::vector<long long> next(falling.size() + 1, 0);
            for (std::size_t i = 0; i < falling.size(); ++i) {
                long long scaled = 0;
                if (mulOverflows(falling[i], root, &scaled) ||
                    addOverflows(next[i], scaled, &next[i]) ||
                    addOverflows(next[i + 1], falling[i], &next[i + 1])) {
                    coefficientsFit = false;
                    return;
                }
            }
            falling.swap(next);
        };
        bool identityOk = true;
        if (first) {
            for (long long factor = 0; factor < n; ++factor) {
                multiplyLinear(unsignedKind ? factor : -factor);
            }
            if (!coefficientsFit) identityOk = false;
            for (long long j = 0; j <= n && identityOk; ++j) {
                long long coefficient = 0;
                const bool rowOk =
                    first ? infinit::discrete::stirlingFirstKind(n, j,
                                                                 &coefficient)
                          : false;
                if (!rowOk) {
                    identityOk = false;
                    break;
                }
                if (unsignedKind) {
                    if (coefficient == std::numeric_limits<long long>::min()) {
                        identityOk = false;
                        break;
                    }
                    const long long expected =
                        coefficient < 0 ? -coefficient : coefficient;
                    if (falling[static_cast<std::size_t>(j)] != expected)
                        identityOk = false;
                } else if (falling[static_cast<std::size_t>(j)] !=
                           coefficient) {
                    identityOk = false;
                }
            }
        } else {
            std::vector<long long> total(static_cast<std::size_t>(n + 1), 0);
            for (long long j = 0; j <= n; ++j) {
                if (j > 0) multiplyLinear(1 - j);
                if (!coefficientsFit) {
                    identityOk = false;
                    break;
                }
                long long coefficient = 0;
                if (!infinit::discrete::stirlingSecondKind(n, j,
                                                           &coefficient)) {
                    identityOk = false;
                    break;
                }
                for (std::size_t i = 0; i < falling.size(); ++i) {
                    long long scaled = 0;
                    if (mulOverflows(falling[i], coefficient, &scaled) ||
                        addOverflows(total[i], scaled, &total[i])) {
                        identityOk = false;
                        break;
                    }
                }
                if (!identityOk) break;
            }
            for (long long i = 0; i <= n && identityOk; ++i) {
                const long long expected = i == n ? 1 : 0;
                if (total[static_cast<std::size_t>(i)] != expected)
                    identityOk = false;
            }
        }
        addCheck(r, "check.discrete_stirling_factorial", identityOk, "", "",
                 first ? (unsignedKind ? "rising factorial expansion"
                                       : "falling factorial expansion")
                       : "x^n expansion in falling factorials");
    }

    answerExact(r, Rational(value),
                std::string(symbol) + "(" + std::to_string(n) + "," +
                    std::to_string(k) + ") = " + std::to_string(value));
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

// A compact partition of n used to draw the Ferrers diagram.  It satisfies
// the requested restriction, so the drawing also documents the family:
// the staircase for unrestricted/distinct, `n-1, 1` for odd n even, and the
// balanced split for at most k parts.
std::vector<long long> canonicalFerrersPartition(long long n,
                                                const std::string& restriction,
                                                long long k) {
    std::vector<long long> parts;
    if (n <= 0) return parts;
    if (restriction == "odd") {
        if (n % 2 == 1) {
            parts.push_back(n);
        } else {
            parts.push_back(n - 1);
            parts.push_back(1);
        }
        return parts;
    }
    if (restriction == "atmost") {
        if (k <= 0) return parts;
        const long long base = n / k;
        const long long extra = n % k;
        for (long long i = 0; i < k; ++i) {
            parts.push_back(base + (i < extra ? 1 : 0));
        }
        while (!parts.empty() && parts.back() == 0) parts.pop_back();
        return parts;
    }
    // Staircase m, m-1, ..., 1 with the leftover added to the largest part;
    // it stays distinct because the largest part only grows.
    long long m = 1;
    while ((m + 1) * (m + 2) / 2 <= n) ++m;
    long long leftover = n - m * (m + 1) / 2;
    for (long long part = m; part >= 1; --part) parts.push_back(part);
    parts.front() += leftover;
    return parts;
}

// Independent recursive count of the partitions of `n` into parts no larger
// than `maxPart`.  `mode` is 0 (all), 1 (distinct) or 2 (odd); used only for
// small n as a cross-check of the table routines.
long long brutePartitions(long long n, long long maxPart, int mode) {
    if (n == 0) return 1;
    if (n < 0 || maxPart <= 0) return 0;
    long long total = 0;
    for (long long part = std::min(n, maxPart); part >= 1; --part) {
        if (mode == 2 && part % 2 == 0) continue;
        total += brutePartitions(n - part, mode == 1 ? part - 1 : part, mode);
    }
    return total;
}

Result partitionsTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_partitions");
    long long n = 0, k = 0;
    if (!intParam(req, "n", 20, &n) || !intParam(req, "k", 3, &k)) {
        return codedFailure("bad_arguments");
    }
    if (n < 0 || n > 400) return codedFailure("bad_arguments");
    const std::string restriction = req.text("restriction", "none");
    if (restriction != "none" && restriction != "distinct" &&
        restriction != "odd" && restriction != "atmost") {
        return codedFailure("bad_arguments");
    }
    if (restriction == "atmost" && (k < 0 || k > 400)) {
        return codedFailure("bad_arguments");
    }
    long long value = 0;
    bool ok = false;
    std::string label;
    std::string generating;
    long long brute = 0;
    if (restriction == "distinct") {
        ok = infinit::discrete::partitionsIntoDistinctParts(n, &value);
        label = "q(" + std::to_string(n) + ")";
        generating = "prod_{i>=1} (1 + x^i)";
        brute = brutePartitions(n, n, 1);
    } else if (restriction == "odd") {
        ok = infinit::discrete::partitionsIntoOddParts(n, &value);
        label = "p_odd(" + std::to_string(n) + ")";
        generating = "prod_{i odd} 1/(1 - x^i)";
        brute = brutePartitions(n, n, 2);
    } else if (restriction == "atmost") {
        ok = infinit::discrete::partitionsWithAtMostKParts(n, k, &value);
        label = "p(" + std::to_string(n) + ", <= " + std::to_string(k) +
                " parts)";
        generating = "prod_{i=1.." + std::to_string(k) + "} 1/(1 - x^i)";
        brute = brutePartitions(n, k, 0);
    } else {
        ok = infinit::discrete::partitionNumber(n, &value);
        label = "p(" + std::to_string(n) + ")";
        generating = "prod_{i>=1} 1/(1 - x^i)";
        brute = brutePartitions(n, n, 0);
    }
    if (!ok) return codedFailure("integer_overflow");

    addStep(r, "step.title.read_the_inputs",
            Sym("n = " + std::to_string(n) + ", restriction = " +
                restriction +
                (restriction == "atmost" ? ", k = " + std::to_string(k)
                                         : "")),
            "step.note.standard_definition");
    addStep(r, "step.title.apply_the_formula", Sym(generating),
            "step.note.discrete_partitions_generating");
    answerExact(r, Rational(value),
                label + " = " + std::to_string(value));
    addCheck(r, "check.definition_applies", true);

    // The table routine is independent of the small-n recursion, so compare
    // them where the recursion is cheap.
    if (n <= 40) {
        addCheck(r, "check.discrete_partition_count", brute == value, "", "",
                 "brute force = " + std::to_string(brute));
    }

    // Euler's theorem and the monotonicity of "at most k parts" are cheap
    // identities that catch a wrong table.
    bool identityOk = true;
    std::string identity = "p(n) >= p(n, <= k parts)";
    if (restriction == "distinct" || restriction == "odd") {
        long long distinct = 0, odd = 0;
        identityOk =
            infinit::discrete::partitionsIntoDistinctParts(n, &distinct) &&
            infinit::discrete::partitionsIntoOddParts(n, &odd) &&
            distinct == odd && distinct == value;
        identity = "q(n) = p_odd(n)";
    } else if (restriction == "atmost") {
        long long all = 0;
        identityOk = infinit::discrete::partitionNumber(n, &all) &&
                     value <= all;
    }
    addCheck(r, "check.discrete_partition_restriction", identityOk, "", "",
             identity);

    // Ferrers/Young diagram of the canonical partition and its conjugate.
    const std::vector<long long> parts =
        canonicalFerrersPartition(n, restriction, k);
    bool diagramOk = true;
    long long sum = 0;
    bool nonIncreasing = true;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        sum += parts[i];
        if (i > 0 && parts[i] > parts[i - 1]) nonIncreasing = false;
    }
    diagramOk = sum == n && nonIncreasing;
    if (restriction == "distinct") {
        for (std::size_t i = 1; i < parts.size(); ++i) {
            if (parts[i] == parts[i - 1]) diagramOk = false;
        }
    } else if (restriction == "odd") {
        for (long long part : parts) {
            if (part % 2 == 0) diagramOk = false;
        }
    } else if (restriction == "atmost") {
        if (static_cast<long long>(parts.size()) > k) diagramOk = false;
    }
    long long diagramSum = 0;
    std::string conjugate;
    if (n <= 40) {
        if (n == 0) {
            r.functions.push_back(
                "empty partition: the Ferrers diagram has no rows");
        } else if (value == 0) {
            // No partition satisfies the restriction, so there is no diagram
            // to contradict the count.
            r.functions.push_back("no partition exists");
            diagramOk = true;
        } else {
            std::string list;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                if (i) list += ", ";
                list += std::to_string(parts[i]);
            }
            r.functions.push_back("Ferrers diagram of " + list + ":");
            std::vector<long long> columns(
                static_cast<std::size_t>(parts.empty() ? 0 : parts.front()),
                0);
            for (long long part : parts) {
                r.functions.push_back(std::string(
                    static_cast<std::size_t>(part), '#'));
                for (long long j = 0; j < part; ++j) {
                    columns[static_cast<std::size_t>(j)] += 1;
                }
            }
            for (std::size_t i = 0; i < columns.size(); ++i) {
                if (i) conjugate += ", ";
                conjugate += std::to_string(columns[i]);
            }
            r.functions.push_back("conjugate partition (column heights): " +
                                  conjugate);
            for (long long height : columns) diagramSum += height;
        }
    } else {
        r.functions.push_back(
            "Ferrers diagram omitted: restrict n <= 40 to draw it");
        if (value == 0) diagramOk = true;
    }
    addCheck(r, "check.discrete_partition_ferrers",
             diagramOk && (value == 0 || n > 40 || diagramSum == n), "", "",
             conjugate);
    return r;
}

// --------------------------------------------------- Fibonacci / Pell tasks
namespace {

bool pellNormIsOne(unsigned long long x, unsigned long long y,
                   unsigned long long D) {
    unsigned long long hiX = 0, loX = 0, hiY = 0, loY = 0;
    multiplyUnsigned64To128(x, x, &hiX, &loX);
    multiplyUnsigned64To128(y, y, &hiY, &loY);
    unsigned long long hiD = 0, loD = 0;
    if (!multiplyU128ByU64(hiY, loY, D, &hiD, &loD)) return false;
    if (hiX < hiD || (hiX == hiD && loX < loD)) return false;
    const unsigned long long lo = loX - loD;
    const unsigned long long borrow = loX < loD ? 1ULL : 0ULL;
    const unsigned long long hi = hiX - hiD - borrow;
    return hi == 0 && lo == 1;
}

} // namespace

Result fibonacciIdentitiesTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_recurrence");
    long long m = 0, n = 0;
    if (!intParam(req, "m", 10, &m) || !intParam(req, "n", 15, &n))
        return codedFailure("bad_arguments");
    if (m < 1 || n < 1 || m > 90 || n > 90)
        return codedFailure("bad_arguments");
    long long Fm = 0, Fn = 0, Fg = 0, Fnm1 = 0, Fnp1 = 0;
    const long long g = std::gcd(m, n);
    if (!infinit::discrete::fibonacciNumber(static_cast<unsigned long long>(m), &Fm) ||
        !infinit::discrete::fibonacciNumber(static_cast<unsigned long long>(n), &Fn) ||
        !infinit::discrete::fibonacciNumber(static_cast<unsigned long long>(g), &Fg) ||
        !infinit::discrete::fibonacciNumber(static_cast<unsigned long long>(n - 1), &Fnm1) ||
        !infinit::discrete::fibonacciNumber(static_cast<unsigned long long>(n + 1), &Fnp1)) {
        return codedFailure("integer_overflow");
    }
    addStep(r, "step.title.discrete_fibonacci_identities",
            Sym("F_" + std::to_string(m) + " = " + std::to_string(Fm) +
                ", F_" + std::to_string(n) + " = " + std::to_string(Fn) +
                ", gcd(" + std::to_string(m) + ", " + std::to_string(n) +
                ") = " + std::to_string(g)),
            "step.note.discrete_fibonacci_identities");
    const long long gcdFib = std::gcd(Fm, Fn);
    const bool gcdOk = gcdFib == Fg;
    unsigned long long hi1 = 0, lo1 = 0, hi2 = 0, lo2 = 0;
    multiplySigned64To128(Fnp1, Fnm1, &hi1, &lo1);
    multiplySigned64To128(Fn, Fn, &hi2, &lo2);
    const unsigned long long diffLo = lo1 - lo2;
    const unsigned long long borrow = lo1 < lo2 ? 1ULL : 0ULL;
    const unsigned long long diffHi = hi1 - hi2 - borrow;
    const long long sign = (n % 2 == 0) ? 1 : -1;
    const bool cassiniOk =
        sign > 0 ? (diffHi == 0 && diffLo == 1)
                 : (diffHi == ~0ULL && diffLo == ~0ULL);
    const long long cassiniValue = cassiniOk ? sign : 0;
    addStep(r, "step.title.discrete_fibonacci_cassini",
            Sym("F_{n-1} F_{n+1} - F_n^2 = " + std::to_string(Fnp1) + "*" +
                std::to_string(Fnm1) + " - " + std::to_string(Fn) + "^2 = " +
                std::to_string(cassiniValue) +
                " = (-1)^" + std::to_string(n) + " = " + std::to_string(sign)),
            "step.note.discrete_fibonacci_cassini");
    answerText(r,
               "gcd(F_" + std::to_string(m) + ", F_" + std::to_string(n) +
                   ") = F_" + std::to_string(g) + " = " + std::to_string(Fg) +
                   "; F_" + std::to_string(n - 1) + "*F_" + std::to_string(n + 1) +
                   " - F_" + std::to_string(n) + "^2 = " + std::to_string(sign),
               "\\gcd(F_" + std::to_string(m) + ", F_" + std::to_string(n) +
                   ") = F_" + std::to_string(g) + " = " + std::to_string(Fg) +
                   ",\\quad F_{" + std::to_string(n - 1) + "}F_{" +
                   std::to_string(n + 1) + "} - F_{" + std::to_string(n) +
                   "}^2 = " + std::to_string(sign));
    addCheck(r, "check.discrete_fibonacci_gcd", gcdOk, "", "",
             "gcd(F_m, F_n) = " + std::to_string(gcdFib) + " = F_" +
                 std::to_string(g) + " = " + std::to_string(Fg));
    addCheck(r, "check.discrete_fibonacci_cassini", cassiniOk, "", "",
             "F_{n-1} F_{n+1} - F_n^2 = " + std::to_string(sign));
    return r;
}

Result pellTopic(const TopicRequest& req) {
    Result r = baseResult("discrete_recurrence");
    long long D = 0;
    if (!intParam(req, "D", 7, &D)) return codedFailure("bad_arguments");
    if (D < 2 || D > 1000000LL) return codedFailure("bad_arguments");
    uint64_t droot = 0, drem = 0;
    infinit::discrete::isqrtRem(static_cast<uint64_t>(D), &droot, &drem);
    if (drem == 0) return codedFailure("bad_arguments");

    // Continued fraction of sqrt(D): the first convergent with norm +1 is
    // the fundamental solution of x^2 - D y^2 = 1.
    const long long a0 = static_cast<long long>(droot);
    long long m = 0, d = 1, a = a0;
    long long pprev = 0, pcur = 1, qprev = 1, qcur = 0;
    long long x1 = 0, y1 = 0;
    bool found = false;
    for (int iter = 0; iter < 10000; ++iter) {
        long long pnext = 0, qnext = 0, term = 0;
        if (mulOverflows(a, pcur, &term) ||
            addOverflows(term, pprev, &pnext) || pnext < 0 ||
            mulOverflows(a, qcur, &term) ||
            addOverflows(term, qprev, &qnext) || qnext < 0)
            return codedFailure("integer_overflow");
        if (pellNormIsOne(static_cast<unsigned long long>(pnext),
                          static_cast<unsigned long long>(qnext),
                          static_cast<unsigned long long>(D))) {
            x1 = pnext;
            y1 = qnext;
            found = true;
            break;
        }
        m = d * a - m;
        d = (D - m * m) / d;
        a = (a0 + m) / d;
        pprev = pcur;
        pcur = pnext;
        qprev = qcur;
        qcur = qnext;
    }
    if (!found || y1 <= 0) return codedFailure("number_too_large");

    long long count = 3;
    if (!intParam(req, "count", 3, &count)) return codedFailure("bad_arguments");
    if (count < 1 || count > 8) return codedFailure("bad_arguments");

    // Verify the CF solution is indeed fundamental: no smaller y works.
    bool fundamental = true;
    if (y1 > 200000) {
        fundamental = false;
    } else {
        for (long long y = 1; y < y1 && fundamental; ++y) {
            const unsigned long long yy = static_cast<unsigned long long>(y);
            const unsigned long long Dy2 =
                static_cast<unsigned long long>(D) * yy * yy;
            const unsigned long long value = Dy2 + 1ULL;
            uint64_t rr = 0, rm = 0;
            infinit::discrete::isqrtRem(value, &rr, &rm);
            if (rm == 0 &&
                static_cast<unsigned long long>(rr) * rr == value)
                fundamental = false;
        }
    }

    std::vector<std::pair<long long, long long>> solutions;
    solutions.push_back({x1, y1});
    long long xk = x1, yk = y1;
    bool normOk = pellNormIsOne(static_cast<unsigned long long>(x1),
                                static_cast<unsigned long long>(y1),
                                static_cast<unsigned long long>(D));
    bool overflow = false;
    for (long long k = 2; k <= count; ++k) {
        long long nx = 0, ny = 0, term1 = 0, term2 = 0, term3 = 0;
        const bool nxOverflow =
            mulOverflows(xk, x1, &term1) ||
            mulOverflows(D, yk, &term2) ||
            mulOverflows(term2, y1, &term3) ||
            addOverflows(term1, term3, &nx) || nx < 0;
        const bool nyOverflow =
            mulOverflows(xk, y1, &term1) ||
            mulOverflows(yk, x1, &term2) ||
            addOverflows(term1, term2, &ny) || ny < 0;
        if (nxOverflow || nyOverflow) {
            overflow = true;
            break;
        }
        xk = nx;
        yk = ny;
        solutions.push_back({xk, yk});
        normOk = normOk &&
                 pellNormIsOne(static_cast<unsigned long long>(xk),
                               static_cast<unsigned long long>(yk),
                               static_cast<unsigned long long>(D));
    }
    if (overflow) return codedFailure("integer_overflow");

    addStep(r, "step.title.discrete_pell_continued_fraction",
            Sym("sqrt(" + std::to_string(D) + ") = [" + std::to_string(a0) +
                "; overline{...}], fundamental solution (x_1, y_1) = (" +
                std::to_string(x1) + ", " + std::to_string(y1) + ")"),
            "step.note.discrete_pell_continued_fraction");
    std::ostringstream plain, latex, gen;
    for (std::size_t i = 0; i < solutions.size(); ++i) {
        if (i) {
            plain << ", ";
            latex << ", ";
            gen << " * (" << solutions[i].first << " + "
                << solutions[i].second << " sqrt(" << D << "))";
        } else {
            gen << "(" << solutions[i].first << " + "
                << solutions[i].second << " sqrt(" << D << "))";
        }
        plain << "(x_" << (i + 1) << ", y_" << (i + 1) << ") = ("
              << solutions[i].first << ", " << solutions[i].second << ")";
        latex << "(x_{" << (i + 1) << "}, y_{" << (i + 1) << "}) = ("
              << solutions[i].first << ", " << solutions[i].second << ")";
    }
    addStep(r, "step.title.discrete_pell_powers",
            Sym("(x + y sqrt(" + std::to_string(D) + "))^k = " + gen.str()),
            "step.note.discrete_pell_powers");
    answerText(r,
               "x^2 - " + std::to_string(D) + " y^2 = 1: " + plain.str(),
               "x^2 - " + std::to_string(D) + "y^2 = 1:\\quad " + latex.str());
    addCheck(r, "check.discrete_pell_norm", normOk && solutions.size() ==
                                                   static_cast<std::size_t>(count),
             "", "", "x_k^2 - D y_k^2 = 1 for every generated solution");
    addCheck(r, "check.discrete_pell_fundamental", fundamental, "", "",
             "no smaller positive y solves the Pell equation");
    return r;
}

Result recurrenceTopic(const TopicRequest& req) {
    const std::string task = trimCopy(req.text("task", "linear"));
    if (task == "master") return masterTheoremTopic(req);
    if (task == "akra") return akraBazziTopic(req);
    if (task == "fibonacci_identities") return fibonacciIdentitiesTopic(req);
    if (task == "pell") return pellTopic(req);
    if (!task.empty() && task != "linear") return codedFailure("bad_arguments");

    Result r = baseResult("discrete_recurrence");
    std::vector<Rational> coeffs, initials;
    if (!parseRationalList(req.listText("coeffs", "1,1"), &coeffs) ||
        !parseRationalList(req.listText("initials", "0,1"), &initials)) {
        return codedFailure("bad_arguments");
    }
    long long index = 0;
    if (!intParam(req, "index", 10, &index)) return codedFailure("bad_arguments");
    if (coeffs.empty() || initials.size() != coeffs.size() || index < 0) {
        return codedFailure("bad_arguments");
    }
    if (coeffs.size() > 8) return codedFailure("number_too_large");

    // Optional forcing f(n) r^n, with f a rational polynomial in ascending n.
    const std::string forcingText = trimCopy(req.listText("forcing", ""));
    if (req.strs.count("forcing") && forcingText.empty()) {
        return codedFailure("bad_arguments");
    }
    const bool hasForcing = !forcingText.empty();
    std::vector<Rational> forcing;
    Rational base(1);
    if (hasForcing) {
        if (!parseRationalList(forcingText, &forcing) || forcing.empty()) {
            return codedFailure("bad_arguments");
        }
        bool nonzero = false;
        for (const auto& coefficient : forcing)
            if (!coefficient.isZero()) nonzero = true;
        if (!nonzero) return codedFailure("bad_arguments");
        const std::string baseText = trimCopy(req.text("base", "1"));
        if (baseText.empty() || !parseRationalToken(baseText, &base)) {
            return codedFailure("bad_arguments");
        }
        if (index > 100000) return codedFailure("number_too_large");
    }
    auto forcingAt = [&](long long n) {
        Rational total(0);
        Rational power(1);
        for (const auto& coefficient : forcing) {
            total = total + coefficient * power;
            power = power * Rational(n);
        }
        return total;
    };

    Rational value;
    if (hasForcing) {
        if (!infinit::discrete::linearRecurrenceNthForced(
                coeffs, initials, forcing, base,
                static_cast<unsigned long long>(index), &value)) {
            return codedFailure("integer_overflow");
        }
    } else if (!infinit::discrete::linearRecurrenceNth(
                   coeffs, initials, static_cast<unsigned long long>(index),
                   &value)) {
        return codedFailure("integer_overflow");
    }
    std::ostringstream relation;
    relation << "a_n = ";
    for (std::size_t i = 0; i < coeffs.size(); ++i) {
        if (i) relation << " + ";
        relation << toPlain(Num(coeffs[i])) << " a_{n-" << (i + 1) << "}";
    }
    if (hasForcing) {
        relation << " + (";
        for (std::size_t i = 0; i < forcing.size(); ++i) {
            if (i) relation << " + ";
            relation << toPlain(Num(forcing[i])) << " n^" << i;
        }
        relation << ")";
        if (!(base == Rational(1)))
            relation << " * " << toPlain(Num(base)) << "^n";
    }
    addStep(r, "step.title.read_the_inputs", Sym(relation.str()),
            "step.note.standard_definition");
    std::vector<Rational> particular;
    int shift = 0;
    ClosedForm form;
    if (hasForcing) {
        ClosedForm forcedForm;
        const bool forcedOk = infinit::discrete::solveForcedLinearRecurrence(
            coeffs, initials, forcing, base, &forcedForm, &particular, &shift);
        if (forcedOk) form = forcedForm;
        if (!form.ok) r.warnings.push_back("warning.recurrence_no_closed_form");
    } else {
        form = infinit::discrete::solveLinearRecurrence(coeffs, initials);
    }
    std::string latex = "a_{" + std::to_string(index) + "} = " +
                        toPlain(Num(value));
    if (form.ok && !form.latex.empty()) {
        addStep(r, "step.title.assemble_the_answer",
                form.expression, "step.note.standard_definition");
        latex += ",\\qquad a_n = " + form.latex;
    }
    if (hasForcing && form.ok && !particular.empty()) {
        auto polynomialText = [&] {
            std::ostringstream body;
            for (std::size_t i = 0; i < particular.size(); ++i) {
                const Rational coefficient = particular[i];
                const bool negative = coefficient.isNeg();
                if (i == 0) {
                    if (negative) body << "-";
                } else {
                    body << (negative ? " - " : " + ");
                }
                const Rational magnitude =
                    negative ? coefficient * Rational(-1) : coefficient;
                if (!(i > 0 && magnitude == Rational(1)))
                    body << toPlain(Num(magnitude)) << (i > 0 ? " " : "");
                if (i == 1) body << "n";
                else if (i > 1) body << "n^" << i;
            }
            return body.str();
        }();
        std::ostringstream ansatz;
        ansatz << "a_n^p = ";
        if (shift == 1) ansatz << "n * ";
        else if (shift > 1) ansatz << "n^" << shift << " * ";
        if (!(base == Rational(1)))
            ansatz << toPlain(Num(base)) << "^n * ";
        ansatz << "(" << polynomialText << ")";
        addStep(r, "step.title.recurrence_forcing_ansatz",
                Sym(ansatz.str()), "step.note.recurrence_forcing_ansatz");
        r.functions.push_back("forcing_base = " + toPlain(Num(base)));
        r.functions.push_back("root_multiplicity = " + std::to_string(shift));
        r.functions.push_back("particular = " + ansatz.str());
    }
    answerExact(r, value, latex);

    // Verify the returned term against the defining recurrence (or the initial
    // values when the index lies inside the seed).  The closed form is checked
    // numerically at n = index as well when it can be evaluated finitely.
    bool consistent = true;
    if (index < static_cast<long long>(initials.size())) {
        consistent = value == initials[static_cast<std::size_t>(index)];
    } else {
        Rational expected(0);
        for (std::size_t i = 0; i < coeffs.size() && consistent; ++i) {
            Rational previous;
            const bool ok = hasForcing
                                ? infinit::discrete::linearRecurrenceNthForced(
                                      coeffs, initials, forcing, base,
                                      static_cast<unsigned long long>(
                                          index - 1 -
                                          static_cast<long long>(i)),
                                      &previous)
                                : infinit::discrete::linearRecurrenceNth(
                                      coeffs, initials,
                                      static_cast<unsigned long long>(
                                          index - 1 -
                                          static_cast<long long>(i)),
                                      &previous);
            if (!ok) {
                consistent = false;
                break;
            }
            expected = expected + coeffs[i] * previous;
        }
        if (hasForcing) {
            Rational basePower(1);
            for (long long step = 0; step < index; ++step)
                basePower = basePower * base;
            expected = expected + forcingAt(index) * basePower;
        }
        consistent = consistent && expected == value;
    }
    if (consistent && form.ok) {
        // Complex-root closed forms carry numerically recovered constants, so
        // they are probed on the first terms where the round-off is harmless;
        // the exact term itself is already checked against the recurrence.
        const bool approximate =
            form.note.find("quadratic_factors") != std::string::npos;
        const long long probe =
            approximate ? std::min<long long>(index, 6) : index;
        Rational probeValue = value;
        bool haveProbe = true;
        if (probe != index) {
            haveProbe =
                hasForcing
                    ? infinit::discrete::linearRecurrenceNthForced(
                          coeffs, initials, forcing, base,
                          static_cast<unsigned long long>(probe), &probeValue)
                    : infinit::discrete::linearRecurrenceNth(
                          coeffs, initials,
                          static_cast<unsigned long long>(probe), &probeValue);
        }
        bool evaluated = false;
        const double at = evalReal(form.expression,
                                   {{"n", static_cast<double>(probe)}},
                                   &evaluated);
        if (haveProbe && evaluated && std::isfinite(at)) {
            const double want = probeValue.toDouble();
            consistent = std::fabs(at - want) <=
                         1e-9 * std::max(1.0, std::fabs(want));
        }
    }
    addCheck(r, "check.values_are_consistent", consistent, "", "",
             "a_{n} = c_1 a_{n-1} + ... + c_k a_{n-k}");

    // The closed form must reproduce the first terms of the forced sequence.
    if (hasForcing && form.ok) {
        const unsigned long long count =
            static_cast<unsigned long long>(std::min<long long>(index, 6)) + 1;
        std::vector<Rational> terms;
        bool matches = infinit::discrete::linearRecurrenceTermsForced(
            coeffs, initials, forcing, base, count, &terms);
        for (unsigned long long n = 0; matches && n < count; ++n) {
            bool evaluated = false;
            const double at = evalReal(form.expression,
                                       {{"n", static_cast<double>(n)}},
                                       &evaluated);
            if (!evaluated || !std::isfinite(at)) {
                matches = false;
                break;
            }
            const double want = terms[static_cast<std::size_t>(n)].toDouble();
            if (std::fabs(at - want) > 1e-9 * std::max(1.0, std::fabs(want)))
                matches = false;
        }
        addCheck(r, "check.recurrence_forcing", matches, "", "",
                 "the closed form reproduces the forced sequence");
    }
    return r;
}

} // namespace topics_discrete_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
