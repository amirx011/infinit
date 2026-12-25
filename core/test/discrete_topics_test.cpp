// Curriculum workbenches for discrete mathematics and probability: each topic
// is exercised through the same TopicRequest path the Flutter app uses, and
// the exact answers are checked against independent reference values.
#include "workbenches/topics.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static void expectNear(double actual, double expected, double tolerance,
                       const std::string& what) {
    const double scale = std::max(1.0, std::fabs(expected));
    expect(std::isfinite(actual) &&
               std::fabs(actual - expected) <= tolerance * scale,
           what + " (got " + std::to_string(actual) + ", want " +
               std::to_string(expected) + ")");
}

static ode::Result run(const std::string& topic,
                       std::map<std::string, double> nums = {},
                       std::map<std::string, std::string> strs = {}) {
    ode::TopicRequest req;
    req.topic = topic;
    req.nums = std::move(nums);
    req.strs = std::move(strs);
    return ode::solveTopic(req);
}

static std::string plain(const ode::Result& r) {
    return r.solution ? ode::toPlain(r.solution) : std::string();
}

static bool checkPassed(const ode::Result& r, const std::string& key) {
    for (const auto& c : r.checks) {
        if (c.nameKey == key) return c.ok;
    }
    return false;
}

static bool hasFn(const ode::Result& r, const std::string& entry) {
    return std::find(r.functions.begin(), r.functions.end(), entry) !=
           r.functions.end();
}

static bool hasWarning(const ode::Result& r, const std::string& key) {
    return std::find(r.warnings.begin(), r.warnings.end(), key) !=
           r.warnings.end();
}

int main() {
    // ------------------------------------------------------------ combinatorics
    ode::Result r = run("discrete_combinations", {{"n", 10}, {"k", 3}});
    expect(r.ok && plain(r) == "120", "C(10,3) = 120");
    expect(r.closedForm, "binomial coefficient is closed form");
    expect(!r.steps.empty() && !r.checks.empty(), "binomial coefficient has work");

    r = run("discrete_permutations", {{"n", 10}, {"r", 3}});
    expect(r.ok && plain(r) == "720", "P(10,3) = 720");

    r = run("discrete_derangements", {{"n", 5}});
    expect(r.ok && plain(r) == "44", "!5 = 44");

    r = run("discrete_stirling", {{"n", 6}, {"k", 3}},
            {{"kind", "second"}});
    expect(r.ok && plain(r) == "90", "S(6,3) = 90");
    r = run("discrete_stirling", {{"n", 6}, {"k", 3}}, {{"kind", "first"}});
    expect(r.ok && plain(r) == "-225", "s(6,3) = -225 (signed)");
    expect(hasFn(r, "s(6, 0..3) = 0, -120, 274, -225"),
           "the signed recurrence table ends at the requested row");
    expect(checkPassed(r, "check.discrete_stirling_recurrence") &&
               checkPassed(r, "check.discrete_stirling_factorial"),
           "the signed value obeys the recurrence and the falling factorial");

    r = run("discrete_stirling", {{"n", 6}, {"k", 3}},
            {{"kind", "first_unsigned"}});
    expect(r.ok && plain(r) == "225", "c(6,3) = 225 (unsigned)");
    expect(hasFn(r, "c(6, 0..3) = 0, 120, 274, 225"),
           "the unsigned recurrence table is positive");
    expect(checkPassed(r, "check.discrete_stirling_factorial"),
           "the rising factorial identity is verified");

    r = run("discrete_stirling", {{"n", 7}, {"k", 3}},
            {{"kind", "second"}});
    expect(r.ok && hasFn(r, "S(7, 0..3) = 0, 1, 63, 301") &&
               checkPassed(r, "check.discrete_stirling_recurrence") &&
               checkPassed(r, "check.discrete_stirling_factorial"),
           "the second-kind row matches x^n = sum S(n,k) (x)_k");

    r = run("discrete_stirling", {{"n", 6}, {"k", 3}},
            {{"kind", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown Stirling kind is refused");

    r = run("discrete_bell", {{"n", 8}});
    expect(r.ok && plain(r) == "4140", "B(8) = 4140");

    r = run("discrete_catalan", {{"n", 8}});
    expect(r.ok && plain(r) == "1430", "C(8) = 1430");

    r = run("discrete_partitions", {{"n", 20}});
    expect(r.ok && plain(r) == "627", "p(20) = 627");
    expect(hasFn(r, "Ferrers diagram of 10, 4, 3, 2, 1:") &&
               hasFn(r, "##########") &&
               hasFn(r, "conjugate partition (column heights): "
                        "5, 4, 3, 2, 1, 1, 1, 1, 1, 1"),
           "p(20) draws the staircase partition and its conjugate");
    expect(checkPassed(r, "check.discrete_partition_count") &&
               checkPassed(r, "check.discrete_partition_ferrers"),
           "the unrestricted count and diagram are verified");

    r = run("discrete_partitions", {{"n", 20}},
            {{"restriction", "distinct"}});
    expect(r.ok && plain(r) == "64", "q(20) = 64 distinct parts");
    expect(checkPassed(r, "check.discrete_partition_count") &&
               checkPassed(r, "check.discrete_partition_restriction"),
           "distinct partitions match the brute force and Euler's theorem");

    r = run("discrete_partitions", {{"n", 20}}, {{"restriction", "odd"}});
    expect(r.ok && plain(r) == "64", "p_odd(20) = 64 odd parts");
    expect(checkPassed(r, "check.discrete_partition_restriction"),
           "Euler's odd-equals-distinct identity holds in both directions");

    r = run("discrete_partitions", {{"n", 7}},
            {{"restriction", "distinct"}});
    expect(r.ok && plain(r) == "5" &&
               hasFn(r, "Ferrers diagram of 4, 2, 1:") &&
               hasFn(r, "conjugate partition (column heights): 3, 2, 1, 1"),
           "q(7) = 5 and its Ferrers diagram is exact");

    r = run("discrete_partitions", {{"n", 20}, {"k", 3}},
            {{"restriction", "atmost"}});
    expect(r.ok && plain(r) == "44", "p(20, at most 3 parts) = 44");
    expect(hasFn(r, "Ferrers diagram of 7, 7, 6:") &&
               checkPassed(r, "check.discrete_partition_count") &&
               checkPassed(r, "check.discrete_partition_restriction"),
           "the balanced three-row diagram and the count check agree");

    r = run("discrete_partitions", {{"n", 0}, {"k", 0}},
            {{"restriction", "atmost"}});
    expect(r.ok && plain(r) == "1", "the empty partition is counted once");

    r = run("discrete_partitions", {{"n", 5}},
            {{"restriction", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown partition restriction is refused");

    r = run("discrete_partitions", {{"n", 5}, {"k", -1}},
            {{"restriction", "atmost"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative part bound is refused");

    r = run("discrete_recurrence", {{"index", 10}},
            {{"coeffs", "1,1"}, {"initials", "0,1"}});
    expect(r.ok && plain(r) == "55", "Fibonacci F(10) = 55");
    expect(r.closedForm && r.solutionLatex.find("sqrt") != std::string::npos,
           "the recurrence also reports the Binet closed form");
    expect(checkPassed(r, "check.values_are_consistent"),
           "the returned term satisfies the defining recurrence");

    // No rational roots, so no closed form, but the recurrence check still
    // runs against the neighbouring terms.
    r = run("discrete_recurrence", {{"index", 6}},
            {{"coeffs", "1,1,1"}, {"initials", "1,2,3"}});
    expect(r.ok && checkPassed(r, "check.values_are_consistent"),
           "an irreducible recurrence is still checked");

    r = run("discrete_recurrence", {{"index", 0}},
            {{"coeffs", "1,1"}, {"initials", "0,1"}});
    expect(r.ok && plain(r) == "0" &&
               checkPassed(r, "check.values_are_consistent"),
           "an index inside the seed matches the initial value");

    // Forced recurrences: polynomial and exponential right-hand sides.
    r = run("discrete_recurrence", {{"index", 5}},
            {{"coeffs", "1"}, {"initials", "0"}, {"forcing", "1"},
             {"base", "1"}});
    expect(r.ok && plain(r) == "5", "a_n = a_{n-1} + 1 gives a_5 = 5");
    expect(checkPassed(r, "check.recurrence_forcing") &&
               checkPassed(r, "check.values_are_consistent"),
           "the forced closed form is verified term by term");
    r = run("discrete_recurrence", {{"index", 5}},
            {{"coeffs", "2"}, {"initials", "0"}, {"forcing", "0,1"}});
    expect(r.ok && plain(r) == "57",
           "a_n = 2 a_{n-1} + n gives a_5 = 57");
    r = run("discrete_recurrence", {{"index", 3}},
            {{"coeffs", "1"}, {"initials", "0"}, {"forcing", "1"},
             {"base", "2"}});
    expect(r.ok && plain(r) == "14",
           "a_n = a_{n-1} + 2^n gives a_3 = 14");
    // A double root at r = 1 uplifts the ansatz to n^2.
    r = run("discrete_recurrence", {{"index", 4}},
            {{"coeffs", "2,-1"}, {"initials", "0,1"}, {"forcing", "1"}});
    expect(r.ok && plain(r) == "10" &&
               checkPassed(r, "check.recurrence_forcing"),
           "a_n = 2 a_{n-1} - a_{n-2} + 1 gives a_4 = 10");
    expect(r.solutionLatex.find("n") != std::string::npos,
           "the forced answer carries a closed form");
    r = run("discrete_recurrence", {{"index", 3}},
            {{"coeffs", "1"}, {"initials", "0"}, {"forcing", ""}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an explicitly empty forcing list is refused");
    r = run("discrete_recurrence", {{"index", 100001}},
            {{"coeffs", "1"}, {"initials", "0"}, {"forcing", "1"}});
    expect(!r.ok && r.errorCode == "number_too_large",
           "a forced term beyond the iteration cap is refused");

    // Complex characteristic roots of order three and four now have a closed
    // form; the exact return value and the first-term check stay exact.
    r = run("discrete_recurrence", {{"index", 6}},
            {{"coeffs", "2,-1,2"}, {"initials", "2,2,3"}});
    expect(r.ok && plain(r) == "63" && r.closedForm &&
               r.solutionLatex.find("cos") != std::string::npos,
           "a cubic with a complex pair reports its closed form");
    expect(checkPassed(r, "check.values_are_consistent"),
           "the complex closed form is checked against the first terms");

    r = run("discrete_recurrence", {{"index", 10}},
            {{"coeffs", "5,-7,5,-6"}, {"initials", "3,5,12,35"}});
    expect(r.ok && plain(r) == "60072" && r.closedForm,
           "two complex pairs still give the exact term");
    expect(checkPassed(r, "check.values_are_consistent"),
           "the two-pair closed form is verified");

    // A repeated complex factor: (C + D n) cos(n*pi/2) + ... .
    r = run("discrete_recurrence", {{"index", 9}},
            {{"coeffs", "0,-2,0,-1"}, {"initials", "1,1,-1,-3"}});
    expect(r.ok && plain(r) == "9" && r.closedForm &&
               checkPassed(r, "check.values_are_consistent"),
           "a repeated complex factor keeps its multiplier");
    // A large index probes the approximate closed form on its first terms.
    r = run("discrete_recurrence", {{"index", 80}},
            {{"coeffs", "0,-2,0,-1"}, {"initials", "1,1,-1,-3"}});
    expect(r.ok && checkPassed(r, "check.values_are_consistent"),
           "a far index does not break the closed-form check");

    // ------------------------------------------------- divide-and-conquer growth
    // Master theorem: the three cases, exact log_b(a) when a is a power of b,
    // a fractional comparison, and the extra logarithm that case 2 adds.
    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "2"}, {"b", "2"}, {"p", "1"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n log n)" && r.closedForm,
           "T(n) = 2T(n/2) + n gives Theta(n log n)");
    expect(checkPassed(r, "check.recurrence_master_exponent") &&
               checkPassed(r, "check.recurrence_master_growth"),
           "the exponent identity and the growth sample both pass");

    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "1"}, {"b", "2"}, {"p", "0"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(log n)",
           "a zero exponent is a logarithm, not 1 log n");

    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "8"}, {"b", "2"}, {"p", "2"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n^3)",
           "T(n) = 8T(n/2) + n^2 is dominated by the leaves");

    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "2"}, {"b", "2"}, {"p", "2"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n^2)",
           "T(n) = 2T(n/2) + n^2 is dominated by the forcing");
    expect(checkPassed(r, "check.recurrence_master_regularity"),
           "case 3 reports the regularity certificate a / b^p < 1");

    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "2"}, {"b", "4"}, {"p", "1/2"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n^(1/2) log n)",
           "log_4(2) = 1/2 equals p, so case 2 adds one logarithm");

    r = run("discrete_recurrence", {},
            {{"task", "master"},
             {"a", "2"},
             {"b", "2"},
             {"p", "1"},
             {"log_power", "2"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n log^3 n)",
           "a log^2 n forcing raises the case-2 logarithm to the third power");

    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "0"}, {"b", "2"}, {"p", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a zero number of subproblems is refused");
    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "2"}, {"b", "1"}, {"p", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a shrink factor of one is refused");
    r = run("discrete_recurrence", {},
            {{"task", "master"}, {"a", "2000000"}, {"b", "2"}, {"p", "1"}});
    expect(!r.ok && r.errorCode == "number_too_large",
           "an oversized branching factor is refused");
    r = run("discrete_recurrence", {},
            {{"task", "master"},
             {"a", "2"},
             {"b", "2"},
             {"p", "1"},
             {"log_power", "-1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative logarithm power is refused");

    // Akra-Bazzi: several shrinking subproblems and fractional shrink factors.
    r = run("discrete_recurrence", {},
            {{"task", "akra"}, {"a", "2"}, {"b", "1/2"}, {"p", "1"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n log n)" &&
               checkPassed(r, "check.recurrence_akra_exponent"),
           "a single 1/2 subproblem reproduces Master case 2");

    r = run("discrete_recurrence", {},
            {{"task", "akra"},
             {"a", "2,2"},
             {"b", "1/2,1/2"},
             {"p", "2"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n^2 log n)",
           "two equal 1/2 subproblems solve to p* = 2");
    expect(checkPassed(r, "check.recurrence_akra_growth"),
           "the two-term growth sample is stable");

    // A shrink factor too close to one needs thousands of levels; the sample
    // gives up and says so instead of pretending to have measured it.
    r = run("discrete_recurrence", {},
            {{"task", "akra"}, {"a", "1"}, {"b", "99/100"}, {"p", "1"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n)",
           "T(n) = T(99n/100) + n is Theta(n)");
    expect(!r.warnings.empty(),
           "an unmeasurable growth sample is skipped with a warning, not faked");

    r = run("discrete_recurrence", {},
            {{"task", "akra"}, {"a", "2"}, {"b", "1/3"}, {"p", "1"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n)",
           "p* = log_3(2) < 1 puts T(n) = 2T(n/3) + n in the forcing class");

    r = run("discrete_recurrence", {},
            {{"task", "akra"}, {"a", "2"}, {"b", "1/2"}, {"p", "0"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n)",
           "p = 0 below p* = 1 leaves Theta(n)");

    r = run("discrete_recurrence", {},
            {{"task", "akra"},
             {"a", "1,1"},
             {"b", "1/2,1/2"},
             {"p", "0"}});
    expect(r.ok && plain(r) == "T(n) = \xce\x98(n)",
           "two unit subproblems at p = 0 still give Theta(n)");

    r = run("discrete_recurrence", {},
            {{"task", "akra"}, {"a", "2,3"}, {"b", "1/2"}, {"p", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "coefficient and shrink lists must have the same length");
    r = run("discrete_recurrence", {},
            {{"task", "akra"}, {"a", "2"}, {"b", "1"}, {"p", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non-shrinking subproblem is refused");
    r = run("discrete_recurrence", {},
            {{"task", "akra"}, {"a", ""}, {"b", "1/2"}, {"p", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an explicitly empty coefficient list is refused");
    r = run("discrete_recurrence", {},
            {{"task", "bogus"}, {"a", "2"}, {"b", "2"}, {"p", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown recurrence task is refused");

    // ------------------------------------------------------------ number theory
    r = run("discrete_crt", {}, {{"moduli", "3,5,7"}, {"residues", "2,3,2"}});
    expect(r.ok, "CRT runs");
    expect(plain(r).find("23") != std::string::npos &&
               plain(r).find("105") != std::string::npos,
           "CRT gives x = 23 mod 105");
    expect(r.steps.size() == 5,
           "the default CRT shows the read step, two merges and two Euclid tables");
    expect(std::any_of(r.steps.begin(), r.steps.end(), [](const auto& step) {
               return step.math &&
                      ode::toPlain(step.math).find(
                          "extended Euclid(15, 7): 15 = 2*7 + 1") !=
                          std::string::npos;
           }),
           "the second merge prints its extended-Euclid divisions");
    expect(checkPassed(r, "check.discrete_crt_solution") &&
               checkPassed(r, "check.discrete_crt_modulus") &&
               checkPassed(r, "check.discrete_crt_inverse"),
           "the CRT residue satisfies every congruence and the inverses are genuine");

    r = run("discrete_crt", {}, {{"moduli", "4,6"}, {"residues", "2,4"}});
    expect(r.ok && plain(r) == "x \u2261 10 (mod 12)",
           "a non-coprime solvable CRT gives x = 10 mod 12");
    expect(r.steps.size() == 3 && r.steps[2].math &&
               ode::toPlain(r.steps[2].math).find("gcd(4, 6) = 2") !=
                   std::string::npos,
           "the non-coprime merge shows the gcd and inverse");
    expect(r.steps[1].math &&
               ode::toPlain(r.steps[1].math).find(
                   "extended Euclid(2, 3): 2 = 0*3 + 2") != std::string::npos,
           "the reduced pair has its own Euclid table");

    r = run("discrete_crt", {}, {{"moduli", "4,6"}, {"residues", "1,2"}});
    expect(!r.ok && r.errorCode == "inconsistent_congruences",
           "a contradictory CRT is refused with a reason");
    expect(r.errorDetail.find("gcd = 2") != std::string::npos,
           "the contradiction names the gcd");

    r = run("discrete_modinv", {{"a", 3}, {"m", 11}});
    expect(r.ok && plain(r) == "4", "3^-1 mod 11 = 4");

    // The self-check multiplies a by its inverse; a negative a and a modulus
    // above 2^53 must survive that step.
    r = run("discrete_modinv", {{"a", -3}, {"m", 11}});
    expect(r.ok && plain(r) == "7", "-3^-1 mod 11 = 7");
    expect(!r.checks.empty() && r.checks.back().ok,
           "the modular check accepts a negative residue");
    r = run("discrete_modinv", {},
            {{"a", "12345678901234567"}, {"m", "1000000000000000003"}});
    expect(r.ok && plain(r) == "95364678639142714",
           "a 64-bit modular inverse stays exact");
    expect(!r.checks.empty() && r.checks.back().ok,
           "the 64-bit inverse passes its self-check");

    // ------------------------------------------------- gcd, Bézout, lcm, Diophantine
    r = run("discrete_gcd", {{"a", 48}, {"b", 18}, {"c", 6}});
    expect(r.ok && plain(r) == "6", "gcd(48, 18) = 6");
    expect(r.steps.size() == 6,
           "gcd shows the read step, Euclid, Bezout, lcm, equation and solutions");
    expect(r.steps[1].math &&
               ode::toPlain(r.steps[1].math) ==
                   "48 = 2*18 + 12; 18 = 1*12 + 6; 12 = 2*6 + 0; gcd = 6",
           "the Euclidean division chain ends at the gcd");
    expect(r.steps[2].math &&
               ode::toPlain(r.steps[2].math) == "6 = 48*(-1) + 18*3",
           "the Bezout identity names both coefficients");
    expect(r.steps[3].math &&
               ode::toPlain(r.steps[3].math) == "lcm(48, 18) = 144",
           "the lcm is the product divided by the gcd");
    expect(r.steps[5].math &&
               ode::toPlain(r.steps[5].math) == "x = -1 + 3t, y = 3 - 8t",
           "the general Diophantine solution carries the step t");
    expect(checkPassed(r, "check.discrete_gcd_divides") &&
               checkPassed(r, "check.discrete_gcd_bezout") &&
               checkPassed(r, "check.discrete_gcd_lcm") &&
               checkPassed(r, "check.discrete_gcd_diophantine"),
           "the gcd, Bezout, lcm and Diophantine checks all pass");

    r = run("discrete_gcd", {{"a", -48}, {"b", 18}, {"c", 12}});
    expect(r.ok && plain(r) == "6", "gcd(-48, 18) = 6");
    expect(r.steps[2].math &&
               ode::toPlain(r.steps[2].math).find("(-48)*1") !=
                   std::string::npos,
           "a negative input keeps its sign in the Bezout identity");
    expect(r.steps[5].math &&
               ode::toPlain(r.steps[5].math) == "x = 2 + 3t, y = 6 + 8t",
           "the sign of the reduced direction follows the negative input");

    r = run("discrete_gcd", {{"a", 0}, {"b", -15}});
    expect(r.ok && plain(r) == "15", "gcd(0, -15) = 15");
    expect(r.steps.size() == 4,
           "a zero input still shows read, Euclid, Bezout and lcm");
    expect(checkPassed(r, "check.discrete_gcd_bezout"),
           "Bezout survives a zero input");

    r = run("discrete_gcd", {{"a", 48}, {"b", 18}, {"c", 7}});
    expect(r.ok && plain(r) == "6",
           "the gcd is still answered when the Diophantine equation has no solution");
    expect(std::find(r.warnings.begin(), r.warnings.end(),
                     "warning.discrete_gcd_no_solution") != r.warnings.end(),
           "an unsolvable Diophantine equation is reported, not hidden");
    expect(r.steps.size() == 5,
           "an unsolvable equation has no general-solution step");

    r = run("discrete_gcd", {{"a", 4000000000.0}, {"b", 4000000001.0}});
    expect(r.ok && plain(r) == "1", "consecutive 4e9 values are coprime");
    expect(std::find(r.warnings.begin(), r.warnings.end(),
                     "warning.discrete_gcd_lcm_overflow") != r.warnings.end(),
           "an lcm beyond 64 bits is reported instead of wrapping");

    r = run("discrete_gcd", {{"a", 0}, {"b", 0}});
    expect(!r.ok && r.errorCode == "bad_arguments", "gcd(0, 0) is refused");
    expect(r.errorDetail.find("undefined") != std::string::npos,
           "gcd(0, 0) says why it is undefined");

    r = run("discrete_gcd", {}, {{"a", "48"}, {"b", "18"}, {"c", "1/2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a fractional Diophantine right-hand side is refused");
    r = run("discrete_gcd", {}, {{"a", "not-a-number"}, {"b", "18"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unreadable input is refused instead of using the default");

    // ------------------------------------------------------ generating functions
    r = run("discrete_genfunc", {{"index", 10}}, {{"task", "recurrence"}});
    expect(r.ok && plain(r) == "55",
           "the Fibonacci generating function has a_10 = 55");
    expect(!r.steps.empty() &&
               r.steps[1].titleKey == "step.title.discrete_genfunc_equation" &&
               r.steps[1].math &&
               ode::toPlain(r.steps[1].math) == "A(x) = (x)/(1 - x - x^2)",
           "the recurrence is rewritten as A(x) = x/(1 - x - x^2)");
    expect(r.steps.size() >= 4 &&
               r.steps.back().titleKey ==
                   "step.title.discrete_genfunc_coefficient",
           "the coefficient step closes the derivation");
    expect(checkPassed(r, "check.discrete_genfunc_series") &&
               checkPassed(r, "check.discrete_genfunc_recurrence") &&
               checkPassed(r, "check.discrete_genfunc_closed_form"),
           "the series, the recurrence and the closed form agree");

    r = run("discrete_genfunc", {{"index", 10}},
            {{"task", "rational"}, {"num", "1"}, {"den", "1,-3,2"}});
    expect(r.ok && plain(r) == "2047", "1/(1 - 3x + 2x^2) gives 2^11 - 1");
    expect(r.steps.size() == 5 &&
               r.steps[2].titleKey ==
                   "step.title.discrete_genfunc_partial_fraction" &&
               r.steps[2].math &&
               ode::toPlain(r.steps[2].math) ==
                   "A(x) = -1/(1 - x) + 2/(1 - 2x)",
           "distinct rational poles split into two partial fractions");
    expect(r.steps[3].math &&
               ode::toPlain(r.steps[3].math) == "a_n = 2*2^(n) - 1",
           "the closed form follows the partial fractions");

    r = run("discrete_genfunc", {{"index", 5}},
            {{"task", "rational"}, {"num", "1"}, {"den", "1,-2,1"}});
    expect(r.ok && plain(r) == "6", "1/(1 - x)^2 has a_5 = 6");
    expect(r.steps[2].math &&
               ode::toPlain(r.steps[2].math) == "A(x) = 1/(1 - x)^2",
           "a repeated pole keeps its power in the expansion");

    r = run("discrete_genfunc", {{"index", 5}},
            {{"task", "rational"}, {"num", "1"}, {"den", "1,0,1"}});
    expect(r.ok && plain(r) == "0", "1/(1 + x^2) has a_5 = 0");
    expect(r.steps.size() == 4,
           "an irreducible quadratic skips the partial-fraction step");
    expect(std::find(r.warnings.begin(), r.warnings.end(),
                     "warning.discrete_genfunc_no_closed_form") ==
               r.warnings.end(),
           "the quadratic still has an exact closed form");

    r = run("discrete_genfunc", {}, {{"task", "convolution"},
                                     {"seq", "1,1,1"},
                                     {"seq2", "1,1"},
                                     {"kind", "ogf"}});
    expect(r.ok && plain(r) == "c_0..c_3 = 1, 2, 2, 1",
           "ordinary convolution of 1,1,1 and 1,1");
    expect(checkPassed(r, "check.discrete_genfunc_convolution"),
           "every ordinary coefficient is checked against the direct sum");

    r = run("discrete_genfunc", {}, {{"task", "convolution"},
                                     {"seq", "1,1,1"},
                                     {"seq2", "1,1"},
                                     {"kind", "egf"}});
    expect(r.ok && plain(r) == "c_0..c_3 = 1, 2, 3, 3",
           "exponential convolution carries binomial weights");
    expect(r.steps[1].math &&
               ode::toPlain(r.steps[1].math) ==
                   "c_n = sum_k C(n,k) a_k b_{n-k}",
           "the EGF rule names the binomial weight");

    r = run("discrete_genfunc", {{"index", 3}},
            {{"task", "rational"}, {"num", "0"}, {"den", "1,-1"}});
    expect(r.ok && plain(r) == "0", "the zero series is answered as zero");

    r = run("discrete_genfunc", {{"index", -1}},
            {{"task", "rational"}, {"num", "1"}, {"den", "1,-1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative coefficient index is refused");
    r = run("discrete_genfunc", {{"index", 3}},
            {{"task", "rational"}, {"num", "1"}, {"den", "0,1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a vanishing constant denominator term is refused");
    r = run("discrete_genfunc", {{"index", 3}},
            {{"task", "rational"}, {"num", "1,0,0"}, {"den", "1,-1"}});
    expect(r.ok && plain(r) == "1",
           "trailing zero numerator coefficients are trimmed, not rejected");
    r = run("discrete_genfunc", {{"index", 3}},
            {{"task", "rational"}, {"num", "1,1"}, {"den", "1,-1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an improper rational function is refused");
    r = run("discrete_genfunc", {{"index", 1000001}},
            {{"task", "rational"}, {"num", "1"}, {"den", "1,-1"}});
    expect(!r.ok && r.errorCode == "number_too_large",
           "an index past the cap is refused");

    // ------------------------------------------------------------------- logic
    r = run("discrete_boolean", {}, {{"formula", "p | !p"}});
    expect(r.ok, "truth table runs");
    expect(plain(r).find("tautology") != std::string::npos,
           "p | !p is a tautology");
    expect(!r.steps.empty(), "the truth table is shown");
    expect(!r.functions.empty() && r.functions[0].find("| 1") != std::string::npos &&
               r.functions[0].find('\n') != std::string::npos,
           "the truth table rows are included, not only the header");
    expect(plain(r).find("SOP = 1") != std::string::npos &&
               plain(r).find("POS = 1") != std::string::npos,
           "a tautology minimizes to the constant one");
    expect(checkPassed(r, "check.discrete_boolean_minimal_sop") &&
               checkPassed(r, "check.discrete_boolean_minimal_pos"),
           "the minimal forms define the same function");
    expect(r.steps.size() == 4,
           "a default formula shows the table, canonical, minimal and map");
    expect(r.functions.size() == 2 &&
               r.functions[1].find("K-map:") != std::string::npos,
           "the Karnaugh map is included with the truth table");

    r = run("discrete_boolean", {}, {{"formula", "p & q"}});
    expect(r.ok && plain(r).find("SOP = p & q") != std::string::npos &&
               plain(r).find("POS = (p) & (q)") != std::string::npos,
           "AND minimizes to one product and two clauses");

    r = run("discrete_boolean", {},
            {{"formula", "p -> q"}, {"formula2", "!p | q"}});
    expect(r.ok && plain(r).find("second formula equivalent") != std::string::npos,
           "material implication matches its disjunctive form");
    expect(checkPassed(r, "check.discrete_boolean_equivalent"),
           "the equivalence certificate passes");

    r = run("discrete_boolean", {},
            {{"formula", "p | q"}, {"formula2", "p"}});
    expect(r.ok && plain(r).find("differs at p=0, q=1") != std::string::npos,
           "a non-equivalence names the first counter-example");
    expect(!checkPassed(r, "check.discrete_boolean_equivalent"),
           "the equivalence certificate fails on a real difference");

    r = run("discrete_boolean", {},
            {{"formula", "p"}, {"formula2", "p &"}});
    expect(!r.ok && r.errorCode == "bad_expression",
           "a malformed second formula is refused");

    // ------------------------------------------------------------------ graphs
    r = run("discrete_graph_paths", {{"n", 4}, {"source", 0}, {"sink", 3}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "shortest"}});
    expect(r.ok && plain(r).find("3") != std::string::npos,
           "shortest path 0 -> 3 is 3");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_dijkstra_rounds" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "settle 0 [0, 1, 4, inf]; "
                                       "settle 1 [0, 1, 2, inf]; "
                                       "settle 2 [0, 1, 2, 3]; "
                                       "settle 3 [0, 1, 2, 3]";
                        }) != r.steps.end(),
           "Dijkstra prints the distance array after every settlement");
    expect(checkPassed(r, "check.discrete_dijkstra_rounds"),
           "the Dijkstra trace keeps settled distances final");
    r = run("discrete_graph_paths", {{"n", 4}, {"source", 0}, {"sink", 3}},
            {{"edges", "0-1:1"}, {"task", "shortest"}});
    expect(r.ok && plain(r) == "distance(0 -> 3) = unreachable",
           "an unreachable sink is reported");
    expect(checkPassed(r, "check.discrete_dijkstra_rounds"),
           "the trace is still verified when the sink is unreachable");
    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "mst"}});
    expect(r.ok && plain(r).find("3") != std::string::npos, "MST weight is 3");
    expect(checkPassed(r, "check.discrete_mst_tree") &&
               checkPassed(r, "check.discrete_mst_cut"),
           "the Kruskal tree and its cut certificate verify");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_kruskal_rounds" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "0-1 add -> 1, 1-2 add -> 2, 2-3 add -> 3";
                        }) != r.steps.end(),
           "Kruskal prints its running total edge by edge");
    expect(checkPassed(r, "check.discrete_kruskal_rounds"),
           "the Kruskal trace re-verifies each decision");
    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,1-2:2,0-2:2,2-3:3"}, {"task", "mst"}});
    expect(r.ok && plain(r) == "MST weight = 6, 0-1, 0-2, 2-3",
           "the heavier cycle edge is rejected");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_kruskal_rounds" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "0-1 add -> 1, 0-2 add -> 3, 1-2 skip, "
                                       "2-3 add -> 6";
                        }) != r.steps.end(),
           "a rejected edge is marked skip in the trace");
    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "mst"},
             {"method", "prim"}});
    expect(r.ok && plain(r) == "MST weight = 3 (Prim order: 0-1, 1-2, 2-3)",
           "Prim grows the tree from vertex 0");
    expect(checkPassed(r, "check.discrete_mst_matches_kruskal") &&
               checkPassed(r, "check.discrete_mst_tree") &&
               checkPassed(r, "check.discrete_mst_cut"),
           "Prim agrees with Kruskal and is certified");
    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "mst"},
             {"method", "boruvka"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown MST method is refused");
    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "maxflow"}});
    expect(r.ok && plain(r) == "max flow = 1", "max flow is 1");
    expect(hasFn(r, "min_cut_S = {0, 1, 2}") &&
               hasFn(r, "min_cut_edges = 2-3 (1)") &&
               hasFn(r, "flow 2-3 = 1/1") &&
               hasFn(r, "flow 0-2 = 1/4"),
           "the residual cut and per-edge flow are printed");
    expect(checkPassed(r, "check.discrete_maxflow_conservation") &&
               checkPassed(r, "check.discrete_maxflow_mincut"),
           "the flow and its minimum cut certify the value");

    // BFS and DFS traces: discovery order plus the queue or active path.
    r = run("discrete_graph_paths", {{"n", 4}, {"source", 0}},
            {{"edges", "0-1:1,0-2:1,1-3:1,2-3:1"}, {"task", "bfs"}});
    expect(r.ok &&
               plain(r) ==
                   "BFS from 0: visit order 0, 1, 2, 3; queue after each "
                   "visit: [1, 2] | [2, 3] | [3] | []",
           "BFS reports the visit order and queue trace");
    expect(checkPassed(r, "check.traversal_covers_reachable_vertices"),
           "BFS reaches every reachable vertex exactly once");

    r = run("discrete_graph_paths", {{"n", 4}, {"source", 0}},
            {{"edges", "2-3:1,0-2:1,1-3:1,0-1:1"}, {"task", "dfs"}});
    expect(r.ok &&
               plain(r) ==
                   "DFS from 0: visit order 0, 1, 3, 2; stack after each "
                   "visit: [0] | [0, 1] | [0, 1, 3] | [0, 2]",
           "DFS is deterministic for any edge order");
    expect(checkPassed(r, "check.traversal_covers_reachable_vertices"),
           "DFS reaches every reachable vertex exactly once");

    r = run("discrete_graph_paths", {{"n", 4}, {"source", 3}},
            {{"edges", "0-1:1,0-2:1,1-3:1,2-3:1"}, {"task", "bfs"}});
    expect(r.ok && plain(r) ==
                       "BFS from 3: visit order 3; queue after each visit: []",
           "a sink-only source yields a one-vertex trace");

    r = run("discrete_graph_paths", {{"n", 4}, {"source", 0}},
            {{"edges", "0-1:1,0-9:1"}, {"task", "bfs"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a traversal refuses an out-of-range edge");

    // DFS order: timestamps, edge classes, topological order and SCCs.
    r = run("discrete_graph_paths", {{"n", 4}, {"source", 0}},
            {{"edges", "0-1:1,1-2:1,2-3:1,0-2:4"}, {"task", "order"}});
    expect(r.ok && plain(r) == "topological order: 0, 1, 2, 3",
           "the default DAG orders as 0, 1, 2, 3");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                     [](const ode::Step& s) {
                         return s.titleKey == "step.title.discrete_dfs_times" &&
                                s.math &&
                                ode::toPlain(s.math) ==
                                    "d/f: 0:[1,8], 1:[2,7], 2:[3,6], 3:[4,5]";
                     }) != r.steps.end(),
           "the discovery and finish times are shown");
    expect(checkPassed(r, "check.discrete_dfs_times") &&
               checkPassed(r, "check.discrete_edge_classes") &&
               checkPassed(r, "check.discrete_topological") &&
               checkPassed(r, "check.discrete_scc"),
           "the timestamp, class, order and SCC checks all pass");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                     [](const ode::Step& s) {
                         return s.titleKey == "step.title.discrete_scc" &&
                                s.math &&
                                ode::toPlain(s.math) ==
                                    "{0}; {1}; {2}; {3}";
                     }) != r.steps.end(),
           "the DAG condenses to singleton components");

    r = run("discrete_graph_paths", {{"n", 3}, {"source", 0}},
            {{"edges", "0-1:1,1-2:1,2-0:1"}, {"task", "order"}});
    expect(r.ok && plain(r).find("directed cycle") == 0,
           "a directed cycle has no topological order");
    expect(std::find(r.warnings.begin(), r.warnings.end(),
                     "warning.discrete_graph_cycle") != r.warnings.end(),
           "the cycle warning is reported");
    expect(checkPassed(r, "check.discrete_topological") &&
               checkPassed(r, "check.discrete_scc") &&
               checkPassed(r, "check.discrete_dfs_times"),
           "the cycle still passes the timestamp and SCC checks");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                     [](const ode::Step& s) {
                         return s.titleKey == "step.title.discrete_cycle" &&
                                s.math &&
                                ode::toPlain(s.math) == "0 -> 1 -> 2 -> 0";
                     }) != r.steps.end(),
           "the cycle is printed edge by edge");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                     [](const ode::Step& s) {
                         return s.titleKey == "step.title.discrete_scc" &&
                                s.math &&
                                ode::toPlain(s.math) == "{0, 1, 2}";
                     }) != r.steps.end(),
           "the cycle is one strongly connected component");

    r = run("discrete_graph_paths", {{"n", 2}, {"source", 0}},
            {{"edges", "0-0:1"}, {"task", "order"}});
    expect(r.ok && plain(r).find("directed cycle 0 -> 0") != std::string::npos,
           "a self-loop is reported as a cycle");

    // Bellman–Ford prints the distance vector after every relaxation pass.
    r = run("discrete_graph_paths", {{"n", 3}, {"source", 0}},
            {{"edges", "1-2:1,0-1:1"}, {"task", "bellman_ford"}});
    expect(r.ok &&
               plain(r) ==
                   "Bellman-Ford from 0: round 1: [0, 1, inf]; round 2: "
                   "[0, 1, 2]; no negative cycle",
           "Bellman–Ford reports every relaxation round");
    expect(checkPassed(r, "check.no_negative_cycle"),
           "Bellman–Ford certifies the absence of a negative cycle");

    r = run("discrete_graph_paths", {{"n", 2}, {"source", 0}},
            {{"edges", "0-1:1,1-0:-2"}, {"task", "bellman_ford"}});
    expect(r.ok && plain(r).find("reachable negative cycle") != std::string::npos,
           "Bellman–Ford reports a reachable negative cycle");
    expect(!checkPassed(r, "check.no_negative_cycle"),
           "the negative-cycle certificate fails");

    // Floyd–Warshall prints the full matrix, inf for unreachable pairs.
    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,1-2:2,0-2:5,2-3:1"}, {"task", "floyd"}});
    expect(r.ok &&
               plain(r) ==
                   "Floyd-Warshall: [0, 1, 3, 4]; [inf, 0, 2, 3]; [inf, inf, "
                   "0, 1]; [inf, inf, inf, 0]; no negative cycle",
           "Floyd–Warshall reports the all-pairs matrix");
    expect(checkPassed(r, "check.no_negative_cycle"),
           "Floyd–Warshall certifies the absence of a negative cycle");

    r = run("discrete_graph_paths", {{"n", 3}},
            {{"edges", "0-1:1"}, {"task", "floyd"}});
    expect(r.ok && plain(r).find("[inf, 0, inf]") != std::string::npos,
           "Floyd–Warshall marks unreachable pairs as inf");

    r = run("discrete_graph_paths", {{"n", 2}},
            {{"edges", "0-1:1,1-0:-2"}, {"task", "floyd"}});
    expect(r.ok && plain(r).find("negative cycle") != std::string::npos,
           "Floyd–Warshall reports a negative cycle");
    expect(!checkPassed(r, "check.no_negative_cycle"),
           "the matrix negative-cycle certificate fails");

    r = run("discrete_graph_paths", {{"n", 4}},
            {{"edges", "0-1:1,0-9:1"}, {"task", "floyd"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "Floyd–Warshall refuses an out-of-range edge");

    r = run("discrete_graph_structure", {{"n", 4}},
            {{"edges", "0-1,1-2,2-3,3-0"}, {"task", "eulerian"}});
    expect(r.ok && plain(r).find("Eulerian circuit") != std::string::npos,
           "a square has an Eulerian circuit");
    r = run("discrete_graph_structure", {{"n", 4}},
            {{"edges", "0-1,1-2,2-3,3-0"}, {"task", "trees"}});
    expect(r.ok && plain(r).find("4") != std::string::npos,
           "a square has four spanning trees");

    // ------------------------------------------------------------------ groups
    r = run("discrete_group", {{"n", 4}},
            {{"task", "cayley"}, {"family", "zn"}});
    expect(r.ok &&
               plain(r) ==
                   "Z_4: 4 elements, abelian, cyclic, generated by 1",
           "the Cayley table of Z_4 is summarised");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_cayley_table" &&
                                   s.math &&
                                   ode::toPlain(s.math).find("3 | 3 0 1 2") !=
                                       std::string::npos;
                        }) != r.steps.end(),
           "the Cayley table is printed row by row");
    expect(checkPassed(r, "check.discrete_cayley_latin") &&
               checkPassed(r, "check.discrete_group_identity") &&
               checkPassed(r, "check.discrete_group_inverses") &&
               checkPassed(r, "check.discrete_group_associative") &&
               checkPassed(r, "check.discrete_group_lagrange"),
           "every group axiom and Lagrange pass for Z_4");

    r = run("discrete_group", {{"n", 3}},
            {{"task", "cayley"}, {"family", "sn"}});
    expect(r.ok && plain(r) == "S_3: 6 elements, non-abelian, not cyclic",
           "S_3 is recognised as non-abelian");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_group_orders" &&
                                   s.math &&
                                   ode::toPlain(s.math).find("(1 2 3):3") !=
                                       std::string::npos;
                        }) != r.steps.end(),
           "the element orders include the 3-cycles");

    r = run("discrete_group", {{"n", 8}},
            {{"task", "cayley"}, {"family", "znstar"}});
    expect(r.ok && plain(r) == "Z_8^*: 4 elements, abelian, not cyclic",
           "the units of Z_8 form the Klein four group");
    r = run("discrete_group", {{"n", 4}},
            {{"task", "cayley"}, {"family", "dn"}});
    expect(r.ok && plain(r) == "D_4: 8 elements, non-abelian, not cyclic",
           "D_4 resolves to the dihedral group of order 8");

    r = run("discrete_group", {{"n", 3}},
            {{"task", "permutation"}, {"perm", "(1 2 3)"},
             {"perm2", "(1 2)"}});
    expect(r.ok && plain(r) == "(1 2 3): order 3, even",
           "a 3-cycle has order 3 and is even");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_permutation_composition" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "(1 2 3) * (1 2) = (1 3): order 2, "
                                       "sign -1";
                        }) != r.steps.end(),
           "the composition with a transposition is a transposition");
    expect(checkPassed(r, "check.discrete_permutation_cycles") &&
               checkPassed(r, "check.discrete_permutation_order") &&
               checkPassed(r, "check.discrete_permutation_parity") &&
               checkPassed(r, "check.discrete_permutation_composition") &&
               checkPassed(r, "check.discrete_permutation_inverse"),
           "the permutation checks re-derive every claim");

    r = run("discrete_group", {{"n", 4}},
            {{"task", "permutation"}, {"perm", "(1 2)(3 4)"},
             {"perm2", "()"}});
    expect(r.ok && plain(r) == "(1 2)(3 4): order 2, even",
           "two disjoint transpositions are even");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_permutation_cycles" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "cycles: (1 2)(3 4); fixed points: none";
                        }) != r.steps.end(),
           "the cycle decomposition is printed");

    r = run("discrete_group", {{"n", 8}},
            {{"task", "subgroup"}, {"family", "zn"}, {"gens", "2"}});
    expect(r.ok && plain(r) == "<2> = {0, 2, 4, 6}: order 4, index 2",
           "the subgroup generated by 2 in Z_8 has index 2");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_subgroup_cosets" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "0H = {0, 2, 4, 6}; 1H = {1, 3, 5, 7}; "
                                       "normal subgroup";
                        }) != r.steps.end(),
           "both cosets are listed and the subgroup is normal");
    expect(checkPassed(r, "check.discrete_subgroup_closed") &&
               checkPassed(r, "check.discrete_subgroup_identity") &&
               checkPassed(r, "check.discrete_subgroup_inverse") &&
               checkPassed(r, "check.discrete_subgroup_cosets") &&
               checkPassed(r, "check.discrete_group_lagrange"),
           "the subgroup and its cosets verify");

    r = run("discrete_group", {{"n", 3}},
            {{"task", "subgroup"}, {"family", "sn"}, {"gens", "(1 2)"}});
    expect(r.ok &&
               plain(r) == "<(1 2)> = {(), (1 2)}: order 2, index 3",
           "a transposition generates a subgroup of order 2 in S_3");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.discrete_subgroup_cosets" &&
                                   s.math &&
                                   ode::toPlain(s.math).find("not normal") !=
                                       std::string::npos;
                        }) != r.steps.end(),
           "the transposition subgroup is not normal in S_3");

    r = run("discrete_group", {},
            {{"task", "verify"}, {"table", "0,1;1,0"}});
    expect(r.ok && plain(r) == "group of order 2, abelian",
           "the two-element table is verified as a group");
    r = run("discrete_group", {},
            {{"task", "verify"}, {"table", "0,1,2;1,2,0;2,0,1"}});
    expect(r.ok && plain(r) == "group of order 3, abelian",
           "the cyclic table of order 3 is verified");

    r = run("discrete_group", {},
            {{"task", "verify"}, {"table", "0,1;0,0"}});
    expect(r.ok && plain(r).find("not a group: associativity fails") == 0,
           "a non-associative table is reported with its axiom");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                   "step.title.discrete_group_axiom_failure";
                        }) != r.steps.end(),
           "the failing axiom gets its own step");
    expect(checkPassed(r, "check.discrete_group_witness"),
           "the associativity witness is re-checked");
    r = run("discrete_group", {},
            {{"task", "verify"}, {"table", "0,0;0,1"}});
    expect(r.ok &&
               plain(r) ==
                   "not a group: inverse fails, element 0 has no two-sided "
                   "inverse",
           "a missing inverse is reported with its element");
    r = run("discrete_group", {},
            {{"task", "verify"}, {"table", "0,1;1,2"}});
    expect(r.ok && plain(r).find("not a group: closure fails") == 0,
           "an out-of-range product is reported as a closure failure");

    r = run("discrete_group", {},
            {{"task", "verify"}, {"table", "0,1;1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non-square table is refused");
    r = run("discrete_group", {{"n", 5}},
            {{"task", "cayley"}, {"family", "sn"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "S_5 is refused by the documented table cap");
    r = run("discrete_group", {{"n", 3}},
            {{"task", "permutation"}, {"perm", "(1 4)"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a point outside the degree is refused");
    r = run("discrete_group", {{"n", 3}},
            {{"task", "permutation"}, {"perm", "rot13"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "unreadable cycle notation is refused");
    r = run("discrete_group", {{"n", 8}},
            {{"task", "subgroup"}, {"family", "zn"}, {"gens", ""}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty generator list is refused instead of using the default");
    r = run("discrete_group", {}, {{"task", "nonsense"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown task is refused");

    // --------------------------------------------------------------- joint pmf
    r = run("prob_joint", {}, {});
    expect(r.ok &&
               plain(r) ==
                   "E[X] = 1/4, E[Y] = 1/2, Var(X) = 3/16, Var(Y) = 1/4, "
                   "Cov = 1/8, corr = 0.5773502692, not independent",
           "the joint summary reports the exact moments and the numeric correlation");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.prob_joint_marginals" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "P(X = (0, 1)) = 3/4, 1/4; "
                                       "P(Y = (0, 1)) = 1/2, 1/2";
                        }) != r.steps.end(),
           "both marginals are printed");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.prob_joint_independence" &&
                                   s.math &&
                                   ode::toPlain(s.math).find(
                                       "P(X = 0, Y = 0) = 1/2") !=
                                       std::string::npos;
                        }) != r.steps.end(),
           "the independence step names the witness cell");
    expect(checkPassed(r, "check.prob_joint_means") &&
               checkPassed(r, "check.prob_joint_covariance") &&
               checkPassed(r, "check.prob_joint_marginals") &&
               checkPassed(r, "check.prob_joint_independence") &&
               checkPassed(r, "check.prob_joint_witness") &&
               checkPassed(r, "check.prob_joint_correlation_bounds"),
           "every summary certificate holds");

    r = run("prob_joint", {},
            {{"task", "summary"}, {"table", "1/4,1/4;1/4,1/4"}});
    expect(r.ok &&
               plain(r) ==
                   "E[X] = 1/2, E[Y] = 1/2, Var(X) = 1/4, Var(Y) = 1/4, "
                   "Cov = 0, corr = 0, independent",
           "a uniform table is independent with zero covariance");

    r = run("prob_joint", {},
            {{"task", "summary"}, {"table", "1,0;0,0"}});
    expect(r.ok && plain(r).find("corr") == std::string::npos,
           "a zero variance omits the correlation");
    expect(std::find(r.warnings.begin(), r.warnings.end(),
                     "warning.prob_joint_zero_variance") != r.warnings.end(),
           "the zero variance is reported as a warning");
    expect(!checkPassed(r, "check.prob_joint_correlation_bounds"),
           "the correlation check is absent when it is undefined");

    r = run("prob_joint", {}, {{"task", "conditional"}, {"given", "1"}});
    expect(r.ok &&
               plain(r) ==
                   "P(Y | X = 1): P(Y = 0) = 0, P(Y = 1) = 1; "
                   "E[Y | X = 1] = 1, Var = 0",
           "the conditional row is normalized");
    expect(checkPassed(r, "check.prob_joint_conditional_sums") &&
               checkPassed(r, "check.prob_joint_conditional_mean") &&
               checkPassed(r, "check.prob_joint_tower"),
           "the conditional certificates hold");

    r = run("prob_joint", {}, {{"task", "independence"}});
    expect(r.ok &&
               plain(r) ==
                   "not independent: P(X = 0, Y = 0) = 1/2 but "
                   "P(X = 0) P(Y = 0) = 3/8",
           "the independence task names the first failing cell");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.prob_joint_product_table" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "P(X = (0, 1)) P(Y = (0, 1)) table "
                                       "3/8, 3/8; 1/8, 1/8";
                        }) != r.steps.end(),
           "the product table is printed");
    expect(checkPassed(r, "check.prob_joint_witness"),
           "the witness check passes");

    r = run("prob_joint", {}, {{"task", "lotus"}, {"g", "x^2 + y^2"}});
    expect(r.ok && plain(r) == "E[x^2 + y^2] = 3/4" && r.closedForm,
           "LOTUS gives the exact quadratic expectation");
    expect(std::find_if(r.steps.begin(), r.steps.end(),
                        [](const ode::Step& s) {
                            return s.titleKey ==
                                       "step.title.prob_joint_tower" &&
                                   s.math &&
                                   ode::toPlain(s.math) ==
                                       "E[g | Y = 0] = 0; E[g | Y = 1] = 3/2; "
                                       "E[g] = 3/4";
                        }) != r.steps.end(),
           "the tower step groups by Y");
    expect(checkPassed(r, "check.prob_joint_expectation") &&
               checkPassed(r, "check.prob_joint_g_values"),
           "the expectation and the pointwise g values verify");

    r = run("prob_joint", {}, {{"task", "lotus"}, {"g", "sin(x)"}});
    expect(r.ok && !r.closedForm && r.hasNumeric &&
               std::fabs(r.numericValue - 0.2103677462) < 1e-9,
           "a non-polynomial g is reported numerically with closedForm false");

    r = run("prob_joint", {}, {{"task", "lotus"}, {"g", "x/y"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non-polynomial g is refused on the exact path");
    r = run("prob_joint", {}, {{"task", "summary"}, {"table", "1/2,1;0,1/4"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a table whose mass is not one is refused");
    r = run("prob_joint", {},
            {{"task", "summary"}, {"table", "1/2,1/2;1/2,-1/2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative probability is refused");
    r = run("prob_joint", {}, {{"task", "summary"}, {"table", "a,b;c,d"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "unreadable cells are refused");
    r = run("prob_joint", {},
            {{"task", "summary"}, {"table", "1/2;1/2"}, {"x", "0,0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "duplicate labels are refused");
    r = run("prob_joint", {}, {{"task", "conditional"}, {"given", "7"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "conditioning on an absent X value is refused");
    r = run("prob_joint", {},
            {{"task", "conditional"}, {"table", "1,0;0,0"}, {"given", "1"}});
    expect(!r.ok && r.errorCode == "not_evaluable",
           "conditioning on a zero-probability value is refused");
    r = run("prob_joint", {}, {{"task", "nonsense"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown task is refused");

    // ------------------------------------------------------- expectation
    r = run("prob_expectation", {}, {});
    expect(r.ok &&
               plain(r) ==
                   "E[X] = 1, E[X^2] = 3/2, E[X^3] = 5/2, Var(X) = 1/2",
           "the default pmf gives the exact binomial moments");
    expect(checkPassed(r, "check.prob_expectation_normalization") &&
               checkPassed(r, "check.prob_expectation_mean") &&
               checkPassed(r, "check.prob_expectation_second_moment") &&
               checkPassed(r, "check.prob_expectation_variance") &&
               checkPassed(r, "check.prob_expectation_mean_numeric"),
           "every pmf moment certificate holds");

    r = run("prob_expectation", {}, {{"task", "lotus"}});
    expect(r.ok && plain(r) == "E[x^2] = 3/2" && r.closedForm,
           "LOTUS is exact for a polynomial g");
    expect(checkPassed(r, "check.prob_expectation_lotus") &&
               checkPassed(r, "check.prob_expectation_lotus_numeric"),
           "the LOTUS certificates hold");

    r = run("prob_expectation", {}, {{"task", "lotus"}, {"g", "exp(x)"}});
    expect(r.ok && !r.closedForm && r.hasNumeric &&
               std::fabs(r.numericValue - 3.456404939) < 1e-8,
           "a non-polynomial g is reported numerically with closedForm false");

    r = run("prob_expectation", {}, {{"task", "mgf"}});
    expect(r.ok &&
               plain(r) ==
                   "M(t) = 1/4*(exp(2*t) + 2*exp(t) + 1), "
                   "M(1) = 3.456404939",
           "the pmf mgf is symbolic and evaluated at t");
    expect(checkPassed(r, "check.prob_expectation_mgf_one") &&
               checkPassed(r, "check.prob_expectation_mgf_value") &&
               checkPassed(r, "check.prob_expectation_mgf_positive"),
           "the mgf certificates hold");

    r = run("prob_expectation", {}, {{"task", "cgf"}});
    expect(r.ok &&
               plain(r) ==
                   "K(t) = ln(1/4*(exp(2*t) + 2*exp(t) + 1)); "
                   "K'(0) = 1, K''(0) = 0.5; E[X] = 1, Var(X) = 1/2",
           "the cgf exposes K and recovers the mean and variance");
    expect(checkPassed(r, "check.prob_expectation_cgf_zero") &&
               checkPassed(r, "check.prob_expectation_cgf_moments"),
           "the cgf certificates hold");

    r = run("prob_expectation", {}, {{"task", "moments"}, {"source", "pdf"}});
    expect(r.ok &&
               plain(r) ==
                   "E[X] = 3/4, E[X^2] = 3/5, E[X^3] = 1/2, Var(X) = 3/80",
           "the default density 3x^2 on [0,1] integrates exactly");
    expect(checkPassed(r, "check.prob_expectation_normalization") &&
               checkPassed(r, "check.prob_expectation_mean") &&
               checkPassed(r, "check.prob_expectation_second_moment") &&
               checkPassed(r, "check.prob_expectation_variance"),
           "every density moment certificate holds");

    r = run("prob_expectation", {},
            {{"task", "lotus"}, {"source", "pdf"}, {"g", "x^2 + x"}});
    expect(r.ok && plain(r) == "E[x^2 + x] = 27/20" && r.closedForm,
           "LOTUS integrates g f exactly");
    expect(checkPassed(r, "check.prob_expectation_lotus"),
           "the density LOTUS certificate holds");

    r = run("prob_expectation", {},
            {{"task", "moments"}, {"source", "pdf"}, {"pdf", "1"},
             {"a", "0"}, {"b", "1"}});
    expect(r.ok &&
               plain(r) ==
                   "E[X] = 1/2, E[X^2] = 1/3, E[X^3] = 1/4, Var(X) = 1/12",
           "the uniform moments are exact");

    r = run("prob_expectation", {}, {{"task", "mgf"}, {"source", "pdf"}});
    expect(r.ok &&
               plain(r) ==
                   "M(t) = 3*(exp(t)*(t^2 - 2*t + 2) - 2)/t^3, "
                   "M(1) = 2.154845485",
           "the density mgf integrates exp(t x) f exactly");
    expect(checkPassed(r, "check.prob_expectation_mgf_one") &&
               checkPassed(r, "check.prob_expectation_mgf_value"),
           "the density mgf certificates hold");

    r = run("prob_expectation", {}, {{"task", "cgf"}, {"source", "pdf"}});
    expect(r.ok &&
               plain(r) ==
                   "K(t) = ln(3*(exp(t)*(t^2 - 2*t + 2) - 2)/t^3); "
                   "K'(0) = 0.75, K''(0) = 0.0375; E[X] = 3/4, "
                   "Var(X) = 3/80",
           "the density cgf recovers the moments numerically");
    expect(checkPassed(r, "check.prob_expectation_cgf_zero") &&
               checkPassed(r, "check.prob_expectation_cgf_moments"),
           "the density cgf certificates hold");

    r = run("prob_expectation", {},
            {{"task", "cgf"}, {"source", "pdf"}, {"pdf", "1"},
             {"a", "0"}, {"b", "1"}});
    expect(r.ok &&
               plain(r).find("K(t) = ln((exp(t) - 1)/t)") !=
                   std::string::npos,
           "the uniform cgf handles its removable singularity");

    r = run("prob_expectation", {},
            {{"task", "mgf"}, {"source", "pdf"},
             {"pdf", "4/(pi*(1+x^2))"}, {"a", "0"}, {"b", "1"}});
    expect(r.ok && !r.closedForm && r.hasNumeric &&
               std::fabs(r.numericValue - 1.617936225) < 1e-8,
           "a non-elementary density mgf falls back to labelled quadrature");
    expect(std::find(r.warnings.begin(), r.warnings.end(),
                     "warning.prob_expectation_mgf_numeric") !=
               r.warnings.end(),
           "the numeric mgf is announced as a warning");

    // Refusals: the law is validated before any answer is produced.
    r = run("prob_expectation", {}, {{"task", "moments"}, {"source", "pdf"},
                                     {"pdf", "1/2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unnormalised density is refused");
    r = run("prob_expectation", {}, {{"task", "moments"}, {"source", "pdf"},
                                     {"a", "1"}, {"b", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty support is refused");
    r = run("prob_expectation", {}, {{"task", "moments"}, {"source", "pdf"},
                                     {"pdf", "x"}, {"a", "-1"}, {"b", "1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a density that is negative somewhere is refused");
    r = run("prob_expectation", {}, {{"task", "moments"}, {"probs", "1/2,1/3"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a pmf whose mass is not one is refused");
    r = run("prob_expectation", {}, {{"task", "moments"}, {"values", "0,0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a repeated pmf value is refused");
    r = run("prob_expectation", {}, {{"task", "lotus"}, {"g", "x/y"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a division by a variable is refused on the exact path");
    r = run("prob_expectation", {}, {{"task", "lotus"}, {"g", "foo"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown symbol is refused");
    r = run("prob_expectation", {}, {{"task", "mgf"}, {"t", "30"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a t outside the documented range is refused");
    r = run("prob_expectation", {}, {{"task", "mgf"}, {"values", "0,100"},
                                     {"probs", "1/2,1/2"}, {"t", "10"}});
    expect(!r.ok && r.errorCode == "number_too_large",
           "an overflowing mgf exponent is refused");
    r = run("prob_expectation", {}, {{"task", "nonsense"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown task is refused");
    r = run("prob_expectation", {}, {{"task", "moments"}, {"source", "no"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown law source is refused");

    // ------------------------------------------------- more distributions
    r = run("prob_more_distributions", {}, {});
    expect(r.ok && !r.closedForm && r.hasNumeric &&
               std::fabs(r.numericValue - 0.2706705665) < 1e-9,
           "the default exponential density evaluates at x = 1");
    expect(checkPassed(r, "check.prob_more_pdf_cdf_consistent"),
           "the exponential density integrates to the CDF difference");
    expect(r.steps.size() >= 3, "a density answer carries at least three steps");

    r = run("prob_more_distributions", {{"x", 1}}, {{"task", "cdf"}});
    expect(r.ok && std::fabs(r.numericValue - 0.8646647168) < 1e-9 &&
               checkPassed(r, "check.probability_is_valid"),
           "the exponential CDF at 1 is 1 - e^-2");

    r = run("prob_more_distributions", {{"x", 0.5}}, {{"task", "quantile"}});
    expect(r.ok && std::fabs(r.numericValue - 0.3465735903) < 1e-9 &&
               checkPassed(r, "check.prob_more_quantile_inverts"),
           "the exponential median is ln(2)/rate");

    r = run("prob_more_distributions", {}, {{"task", "moments"}});
    expect(r.ok && r.closedForm &&
               plain(r) == "E[X] = 1/2, E[X^2] = 1/2, Var(X) = 1/4",
           "the exponential moments are exact rationals");
    expect(checkPassed(r, "check.prob_more_variance_identity") &&
               checkPassed(r, "check.prob_more_variance_nonnegative") &&
               checkPassed(r, "check.prob_more_mean_tail"),
           "the exponential moment certificates hold");

    r = run("prob_more_distributions", {}, {{"task", "memoryless"}});
    expect(r.ok && checkPassed(r, "check.prob_more_memoryless") &&
               r.steps.size() >= 3,
           "the exponential is memoryless and says so in three steps");

    // Uniform: exact density, CDF, quantile and moments.
    r = run("prob_more_distributions", {{"x", 0.25}},
            {{"family", "uniform"}, {"task", "density"}});
    expect(r.ok && r.closedForm && plain(r) == "1",
           "the uniform density on [0,1] is 1");
    r = run("prob_more_distributions", {{"x", 0.25}},
            {{"family", "uniform"}, {"task", "cdf"}});
    expect(r.ok && plain(r) == "1/4", "the uniform CDF at 1/4 is 1/4");
    r = run("prob_more_distributions", {{"x", 0.25}},
            {{"family", "uniform"}, {"task", "quantile"}});
    expect(r.ok && plain(r) == "1/4" && r.closedForm,
           "the uniform quantile at 1/4 is 1/4");
    r = run("prob_more_distributions", {}, {{"family", "uniform"},
                                           {"task", "moments"}});
    expect(r.ok && plain(r) == "E[X] = 1/2, E[X^2] = 1/3, Var(X) = 1/12",
           "the uniform moments are exact");
    r = run("prob_more_distributions", {{"x", 2}},
            {{"family", "uniform"}, {"task", "cdf"}});
    expect(r.ok && plain(r) == "1", "the uniform CDF saturates outside support");
    r = run("prob_more_distributions", {}, {{"family", "uniform"},
                                           {"task", "memoryless"}});
    expect(r.ok && !checkPassed(r, "check.prob_more_memoryless"),
           "the uniform is not memoryless and the check says so");

    // Discrete uniform on {1,...,6}: a die.
    r = run("prob_more_distributions", {{"x", 4}},
            {{"family", "uniform_disc"}, {"a", "1"}, {"b", "6"},
             {"task", "density"}});
    expect(r.ok && plain(r) == "1/6", "a fair die has mass 1/6 at 4");
    expect(checkPassed(r, "check.prob_more_pmf_normalized"),
           "the die pmf sums to one");
    r = run("prob_more_distributions", {{"x", 4}},
            {{"family", "uniform_disc"}, {"a", "1"}, {"b", "6"},
             {"task", "cdf"}});
    expect(r.ok && plain(r) == "2/3", "P(D <= 4) = 2/3 on a fair die");
    r = run("prob_more_distributions", {{"x", 0.5}},
            {{"family", "uniform_disc"}, {"a", "1"}, {"b", "6"},
             {"task", "quantile"}});
    expect(r.ok && plain(r) == "3" &&
               checkPassed(r, "check.prob_more_quantile_inverts"),
           "the die median is 3");
    r = run("prob_more_distributions", {},
            {{"family", "uniform_disc"}, {"a", "1"}, {"b", "6"},
             {"task", "moments"}});
    expect(r.ok && plain(r) == "E[X] = 7/2, E[X^2] = 91/6, Var(X) = 35/12",
           "the die moments are exact");

    // Weibull with shape 3: no rational moments, labelled numeric.
    r = run("prob_more_distributions", {{"x", 1}},
            {{"family", "weibull"}, {"task", "density"}});
    expect(r.ok && !r.closedForm &&
               std::fabs(r.numericValue - 3.0 / std::exp(1.0)) < 1e-9,
           "the Weibull(3) density at 1 is 3/e");
    r = run("prob_more_distributions", {},
            {{"family", "weibull"}, {"task", "moments"}});
    expect(r.ok && !r.closedForm && r.hasNumeric &&
               std::fabs(r.numericValue - 0.8929795116) < 1e-8 &&
               checkPassed(r, "check.prob_more_mean_tail"),
           "the Weibull mean is Gamma(4/3)");
    r = run("prob_more_distributions", {{"x", 0.5}},
            {{"family", "weibull"}, {"task", "quantile"}});
    expect(r.ok && checkPassed(r, "check.prob_more_quantile_inverts"),
           "the Weibull quantile inverts its own CDF");
    r = run("prob_more_distributions", {}, {{"family", "weibull"},
                                           {"shape", "1"},
                                           {"task", "memoryless"}});
    expect(r.ok && checkPassed(r, "check.prob_more_memoryless"),
           "a Weibull with shape 1 is the exponential and is memoryless");
    r = run("prob_more_distributions", {}, {{"family", "weibull"},
                                           {"shape", "2"},
                                           {"task", "memoryless"}});
    expect(r.ok && !checkPassed(r, "check.prob_more_memoryless"),
           "a Weibull with shape 2 is not memoryless");

    // Lognormal.
    r = run("prob_more_distributions", {{"x", 2}},
            {{"family", "lognormal"}, {"task", "density"}});
    expect(r.ok && std::fabs(r.numericValue - 0.1568740193) < 1e-9,
           "the standard lognormal density at 2 is 0.1568740193");
    r = run("prob_more_distributions", {},
            {{"family", "lognormal"}, {"task", "moments"}});
    expect(r.ok && !r.closedForm &&
               std::fabs(r.numericValue - std::exp(0.5)) < 1e-9 &&
               checkPassed(r, "check.prob_more_mean_tail"),
           "the lognormal mean is exp(1/2)");
    r = run("prob_more_distributions", {{"x", 0.5}},
            {{"family", "lognormal"}, {"task", "quantile"}});
    expect(r.ok && checkPassed(r, "check.prob_more_quantile_inverts"),
           "the lognormal median is 1");

    // Cauchy: density and CDF are elementary, moments are not defined.
    r = run("prob_more_distributions", {{"x", 1}},
            {{"family", "cauchy"}, {"task", "cdf"}});
    expect(r.ok && std::fabs(r.numericValue - 0.75) < 1e-12,
           "the standard Cauchy CDF at 1 is 3/4");
    r = run("prob_more_distributions", {{"x", 0.75}},
            {{"family", "cauchy"}, {"task", "quantile"}});
    expect(r.ok && std::fabs(r.numericValue - 1.0) < 1e-9,
           "the Cauchy upper quartile is 1");
    r = run("prob_more_distributions", {}, {{"family", "cauchy"},
                                           {"task", "moments"}});
    expect(!r.ok && r.errorCode == "prob.moment_undefined",
           "the Cauchy mean is refused as undefined");

    // Laplace.
    r = run("prob_more_distributions", {{"x", 1}},
            {{"family", "laplace"}, {"task", "cdf"}});
    expect(r.ok && std::fabs(r.numericValue - (1.0 - 0.5 / std::exp(1.0))) <
                       1e-9,
           "the Laplace CDF at 1 is 1 - 1/(2e)");
    r = run("prob_more_distributions", {{"x", 0.75}},
            {{"family", "laplace"}, {"task", "quantile"}});
    expect(r.ok && std::fabs(r.numericValue - std::log(2.0)) < 1e-9,
           "the Laplace upper quartile is ln 2");
    r = run("prob_more_distributions", {}, {{"family", "laplace"},
                                           {"task", "moments"}});
    expect(r.ok && r.closedForm &&
               plain(r) == "E[X] = 0, E[X^2] = 2, Var(X) = 2",
           "the standard Laplace moments are exact");

    // Pareto with x_m = 1 and alpha = 3.
    r = run("prob_more_distributions", {{"x", 2}},
            {{"family", "pareto"}, {"task", "density"}});
    expect(r.ok && std::fabs(r.numericValue - 3.0 / 16.0) < 1e-12,
           "the Pareto(1, 3) density at 2 is 3/16");
    r = run("prob_more_distributions", {{"x", 2}},
            {{"family", "pareto"}, {"task", "cdf"}});
    expect(r.ok && std::fabs(r.numericValue - 0.875) < 1e-12,
           "the Pareto(1, 3) CDF at 2 is 7/8");
    r = run("prob_more_distributions", {},
            {{"family", "pareto"}, {"task", "moments"}});
    expect(r.ok && r.closedForm &&
               plain(r) == "E[X] = 3/2, E[X^2] = 3, Var(X) = 3/4",
           "the Pareto(1, 3) moments are exact");
    expect(checkPassed(r, "check.prob_more_mean_tail"),
           "the Pareto mean agrees with the tail integral");
    r = run("prob_more_distributions", {}, {{"family", "pareto"},
                                           {"task", "memoryless"}});
    expect(r.ok && checkPassed(r, "check.prob_more_memoryless"),
           "the Pareto is memoryless in the scale-free sense");
    r = run("prob_more_distributions", {}, {{"family", "pareto"},
                                           {"shape", "1.5"},
                                           {"task", "moments"}});
    expect(!r.ok && r.errorCode == "prob.moment_undefined",
           "a Pareto variance with alpha = 1.5 is refused");

    // Multinomial.
    r = run("prob_more_distributions", {}, {{"family", "multinomial"},
                                           {"task", "density"}});
    expect(r.ok && r.closedForm && plain(r) == "35/432",
           "the multinomial pmf is exact while the factorials fit");
    expect(checkPassed(r, "check.probability_is_valid") &&
               checkPassed(r, "check.prob_more_counts_sum"),
           "the multinomial pmf certificates hold");
    r = run("prob_more_distributions", {{"n", 60}},
            {{"family", "multinomial"}, {"task", "density"},
             {"counts", "30,20,10"}});
    expect(r.ok && !r.closedForm && r.hasNumeric &&
               std::find(r.warnings.begin(), r.warnings.end(),
                         "warning.prob_more_pmf_rounded") != r.warnings.end(),
           "a large multinomial pmf falls back to a labelled numeric value");
    r = run("prob_more_distributions", {}, {{"family", "multinomial"},
                                           {"task", "moments"}});
    expect(r.ok && r.closedForm &&
               plain(r).find("E[N] = (5, 10/3, 5/3)") == 0,
           "the multinomial means are n p_i");
    expect(checkPassed(r, "check.prob_more_variance_identity") &&
               checkPassed(r, "check.prob_more_mean_sum"),
           "the multinomial covariance row sums to zero");

    // Bivariate normal.
    r = run("prob_more_distributions", {},
            {{"family", "bivariate_normal"}, {"task", "density"}});
    expect(r.ok && std::fabs(r.numericValue - 1.0 / (2.0 * 3.14159265358979)) <
                       1e-9,
           "the standard bivariate normal density at origin is 1/(2 pi)");
    expect(checkPassed(r, "check.prob_more_bivariate_marginal"),
           "integrating out Y gives the marginal density");
    r = run("prob_more_distributions", {},
            {{"family", "bivariate_normal"}, {"task", "cdf"}});
    expect(r.ok && std::fabs(r.numericValue - 0.25) < 1e-9 &&
               checkPassed(r, "check.prob_more_frechet_bound"),
           "independent standard normals have Phi2(0,0) = 1/4");
    r = run("prob_more_distributions", {{"x", 0.5}, {"y", 0.5},
                                       {"rho", 0.5}},
            {{"family", "bivariate_normal"}, {"task", "cdf"}});
    expect(r.ok && r.numericValue > 0.478 && r.numericValue < 0.6915,
           "positive correlation raises the joint CDF at (0.5, 0.5)");
    r = run("prob_more_distributions", {},
            {{"family", "bivariate_normal"}, {"task", "moments"}});
    expect(r.ok && r.closedForm &&
               plain(r) == "E[X] = 0, E[Y] = 0, Var(X) = 1, Var(Y) = 1, "
                           "Cov(X, Y) = 0, Corr(X, Y) = 0",
           "the standard bivariate moments are exact");

    // Relations between families.
    r = run("prob_more_distributions", {}, {{"task", "relations"}});
    expect(r.ok && r.steps.size() == 5,
           "the relations task reports five identities");
    for (const char* key : {"check.prob_more_relation_exponential",
                            "check.prob_more_relation_chi2",
                            "check.prob_more_relation_beta",
                            "check.prob_more_relation_uniform",
                            "check.prob_more_relation_normal_square"}) {
        expect(checkPassed(r, key), std::string("relation holds: ") + key);
    }

    // Refusals.
    r = run("prob_more_distributions", {},
            {{"family", "uniform"}, {"a", "2"}, {"b", "1"},
             {"task", "moments"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty uniform support is refused");
    r = run("prob_more_distributions", {}, {{"family", "weibull"},
                                           {"shape", "0"},
                                           {"task", "moments"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a zero Weibull shape is refused");
    r = run("prob_more_distributions", {}, {{"family", "bivariate_normal"},
                                           {"rho", "1"},
                                           {"task", "moments"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a perfect bivariate correlation is refused");
    r = run("prob_more_distributions", {}, {{"family", "bivariate_normal"},
                                           {"rho", "0.99"},
                                           {"task", "cdf"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a bivariate CDF beyond the documented correlation cap is refused");
    r = run("prob_more_distributions", {}, {{"family", "multinomial"},
                                           {"task", "cdf"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "the multinomial has no scalar CDF");
    r = run("prob_more_distributions", {}, {{"family", "multinomial"},
                                           {"task", "density"},
                                           {"probs", "1/2,1/4"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "multinomial probabilities that do not sum to one are refused");
    r = run("prob_more_distributions", {}, {{"family", "multinomial"},
                                           {"task", "density"},
                                           {"counts", "5,3,3"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "multinomial counts that do not sum to n are refused");
    r = run("prob_more_distributions", {}, {{"family", "bivariate_normal"},
                                           {"task", "memoryless"}});
    expect(!r.ok && r.errorCode == "prob.memoryless_not_applicable",
           "the bivariate normal has no memoryless property to check");
    r = run("prob_more_distributions", {}, {{"family", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown family is refused");
    r = run("prob_more_distributions", {}, {{"task", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown task is refused");
    r = run("prob_more_distributions", {{"x", 1e5}}, {{"task", "density"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an evaluation point outside the documented range is refused");

    // ------------------------------------------------------- estimation
    r = run("prob_estimation", {}, {});
    expect(r.ok && r.closedForm && plain(r) == "7/2",
           "the default normal mean is the sample mean");
    expect(r.steps.size() >= 3, "an MLE answer carries at least three steps");
    expect(checkPassed(r, "check.prob_estimation_score"),
           "the normal score sums to zero at the mean");

    r = run("prob_estimation", {}, {{"task", "moments"}});
    expect(r.ok && plain(r) == "7/2" &&
               checkPassed(r, "check.prob_estimation_moments"),
           "the method of moments reproduces the sample mean");

    r = run("prob_estimation", {}, {{"task", "bias"}});
    expect(r.ok && plain(r) == "E[xbar] = 7/2, bias = 0, Var = 35/72, MSE = 35/72",
           "the normal mean is unbiased with variance sigma^2/n");
    expect(checkPassed(r, "check.prob_estimation_mse_identity"),
           "the MSE identity holds for the normal mean");

    r = run("prob_estimation", {}, {{"task", "fisher"}});
    expect(r.ok && plain(r) == "I(theta) = 12/35, n I(theta) = 72/35",
           "the normal Fisher information is n/sum of squares");
    expect(checkPassed(r, "check.prob_estimation_fisher"),
           "the Fisher information matches the variance of the score");

    r = run("prob_estimation", {}, {{"task", "crlb"}});
    expect(r.ok && plain(r) ==
               "CRLB = 35/72, Var(unbiased) = 35/72, efficiency = 1",
           "the sample mean attains the Cramer-Rao bound");
    expect(checkPassed(r, "check.prob_estimation_crlb"),
           "the efficiency is inside the unit interval");

    r = run("prob_estimation", {}, {{"task", "sufficiency"}});
    expect(r.ok && checkPassed(r, "check.prob_estimation_sufficiency"),
           "the likelihood ratio depends on the data only through the mean");

    // The biased variance estimator: bias -sigma^2/n, efficiency (n-1)/n.
    r = run("prob_estimation", {}, {{"parameter", "variance"}, {"task", "bias"}});
    expect(r.ok && plain(r) ==
               "E[sigma2_hat] = 175/72, bias = -35/72, Var = 6125/2592, "
               "MSE = 13475/5184",
           "the MLE of the variance is biased by -sigma^2/n");
    r = run("prob_estimation", {}, {{"parameter", "variance"}, {"task", "crlb"}});
    expect(r.ok && plain(r) ==
               "CRLB = 1225/432, Var(unbiased) = 245/72, efficiency = 5/6",
           "the unbiased variance estimator has efficiency (n-1)/n");

    // Exponential: the reciprocal mean is biased at finite n.
    r = run("prob_estimation", {}, {{"family", "exponential"}, {"task", "mle"}});
    expect(r.ok && plain(r) == "2/7", "the exponential MLE is 1/mean");
    r = run("prob_estimation", {}, {{"family", "exponential"}, {"task", "bias"}});
    expect(r.ok && plain(r) ==
               "E[lambda_hat] = 12/35, bias = 2/35, Var = 36/1225, "
               "MSE = 8/245",
           "the exponential MLE is biased upward by lambda/(n-1)");
    r = run("prob_estimation", {}, {{"family", "exponential"}, {"task", "crlb"}});
    expect(r.ok && plain(r) ==
               "CRLB = 2/147, Var(unbiased) = 1/49, efficiency = 2/3",
           "the unbiased exponential estimator is below the bound");
    r = run("prob_estimation", {}, {{"family", "exponential"},
                                    {"task", "fisher"}});
    expect(r.ok && checkPassed(r, "check.prob_estimation_fisher"),
           "the exponential Fisher information is 1/lambda^2");

    // Bernoulli and Poisson: exact and efficient.
    r = run("prob_estimation", {{}},
            {{"family", "bernoulli"}, {"data", "0,1,1,0,1,1"},
             {"task", "crlb"}});
    expect(r.ok && plain(r) ==
               "CRLB = 1/27, Var(unbiased) = 1/27, efficiency = 1",
           "the Bernoulli proportion attains its bound");
    r = run("prob_estimation", {{}},
            {{"family", "poisson"}, {"data", "1,3,2,4,0,2"},
             {"task", "bias"}});
    expect(r.ok && plain(r) == "E[lambda_hat] = 2, bias = 0, Var = 1/3, MSE = 1/3",
           "the Poisson mean is unbiased with variance lambda/n");
    r = run("prob_estimation", {{}},
            {{"family", "poisson"}, {"data", "1,3,2,4,0,2"},
             {"task", "fisher"}});
    expect(r.ok && checkPassed(r, "check.prob_estimation_fisher"),
           "the Poisson Fisher information is 1/lambda");

    // Uniform on [0, theta]: the MLE is the maximum, and it is biased.
    r = run("prob_estimation", {{}},
            {{"family", "uniform"}, {"data", "1,4,2,3"}, {"task", "mle"}});
    expect(r.ok && plain(r) == "4" &&
               checkPassed(r, "check.prob_estimation_boundary"),
           "the uniform MLE is the sample maximum on the boundary");
    r = run("prob_estimation", {{}},
            {{"family", "uniform"}, {"data", "1,4,2,3"}, {"task", "moments"}});
    expect(r.ok && plain(r) == "5",
           "the method of moments gives twice the sample mean");
    r = run("prob_estimation", {{}},
            {{"family", "uniform"}, {"data", "1,4,2,3"}, {"task", "bias"}});
    expect(r.ok && plain(r) ==
               "E[max(x)] = 16/5, bias = -4/5, Var = 32/75, MSE = 16/15",
           "the uniform maximum underestimates theta on average");
    r = run("prob_estimation", {{}},
            {{"family", "uniform"}, {"data", "1,4,2,3"}, {"task", "crlb"}});
    expect(r.ok &&
               std::find(r.warnings.begin(), r.warnings.end(),
                         "warning.prob_estimation_irregular") != r.warnings.end() &&
               checkPassed(r, "check.prob_estimation_superefficient"),
           "the uniform beats the nominal bound and says the bound does not apply");

    // Degenerate samples and refusals.
    r = run("prob_estimation", {{}},
            {{"family", "normal"}, {"data", "2,2,2,2"}, {"task", "mle"}});
    expect(r.ok && plain(r) == "2" &&
               checkPassed(r, "check.prob_estimation_constant_sample"),
           "a constant sample still has a mean, and the check says why");
    r = run("prob_estimation", {{}},
            {{"family", "normal"}, {"data", "2,2,2,2"}, {"task", "fisher"}});
    expect(!r.ok && r.errorCode == "not_evaluable",
           "a constant sample has infinite Fisher information");
    r = run("prob_estimation", {{}}, {{"family", "bernoulli"},
                                      {"data", "0,0,0,0"}, {"task", "fisher"}});
    expect(!r.ok && r.errorCode == "not_evaluable",
           "an all-zero Bernoulli sample has infinite Fisher information");
    r = run("prob_estimation", {{}}, {{"family", "bernoulli"},
                                      {"data", "0,1,2"}, {"task", "mle"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non-binary Bernoulli sample is refused");
    r = run("prob_estimation", {{}}, {{"family", "poisson"},
                                      {"data", "1,2.5"}, {"task", "mle"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non-integer Poisson sample is refused");
    r = run("prob_estimation", {{}}, {{"family", "uniform"},
                                      {"data", "-1,2"}, {"task", "mle"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative uniform sample is refused");
    r = run("prob_estimation", {{}}, {{"family", "exponential"},
                                      {"data", "1,2"}, {"task", "mle"}});
    expect(!r.ok && r.errorCode == "not_evaluable",
           "the exponential estimator needs at least three observations");
    r = run("prob_estimation", {{}}, {{"family", "exponential"},
                                      {"parameter", "mean"}, {"task", "mle"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a parameter that the family does not have is refused");
    r = run("prob_estimation", {{}}, {{"family", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown family is refused");
    r = run("prob_estimation", {{}}, {{"task", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown task is refused");

    // --------------------------------------------------- proportion tests
    r = run("prob_tests_proportion");
    expect(r.ok && !r.closedForm && r.hasNumeric,
           "the z-test answers with a normal tail, not a closed form");
    expectNear(r.numericValue, 0.31731050786, 1e-8,
               "55/100 against p0 = 1/2 gives p = 0.3173");
    expect(r.steps.size() >= 4,
           "a proportion test states the hypotheses, statistic, p and decision");
    expect(checkPassed(r, "check.prob_prop_size") &&
               checkPassed(r, "check.prob_prop_decision"),
           "the z-test p-value is a probability and matches the decision");

    r = run("prob_tests_proportion", {},
            {{"successes", "45"}, {"p0", "1/2"}, {"alternative", "greater"}});
    expect(r.ok && r.hasNumeric, "the one-sided upper z-test answers");
    expectNear(r.numericValue, 0.8413447461, 1e-8,
               "z = -1 has upper tail 0.8413");
    expect(hasFn(r, "decision: do not reject H0"),
           "z = -1 does not reject the upper-tail null");

    r = run("prob_tests_proportion", {},
            {{"test", "two_proportion"}, {"successes", "40"}, {"n", "100"},
             {"successes2", "60"}, {"n2", "120"}});
    expect(r.ok && r.hasNumeric, "the pooled two-proportion z-test answers");
    expectNear(r.numericValue, 0.1380107376, 1e-8,
               "40/100 vs 60/120 gives p = 0.1380");
    expect(checkPassed(r, "check.prob_prop_statistic"),
           "the pooled statistic is non-negative");

    r = run("prob_tests_proportion", {},
            {{"test", "binomial_exact"}, {"successes", "8"}, {"n", "10"},
             {"p0", "1/2"}});
    expect(r.ok && plain(r) == "7/64" && r.closedForm,
           "the exact binomial two-sided p-value for 8 of 10 is 7/64");
    expect(checkPassed(r, "check.prob_prop_tail_complement"),
           "the exact upper tail matches one minus the lower CDF");
    r = run("prob_tests_proportion", {},
            {{"test", "binomial_exact"}, {"successes", "8"}, {"n", "10"},
             {"p0", "1/2"}, {"alternative", "greater"}});
    expect(r.ok && plain(r) == "7/128", "the exact upper tail is 7/128");
    r = run("prob_tests_proportion", {},
            {{"test", "binomial_exact"}, {"successes", "8"}, {"n", "10"},
             {"p0", "1/2"}, {"alternative", "less"}});
    expect(r.ok && plain(r) == "1013/1024", "the exact lower tail is 1013/1024");

    r = run("prob_tests_proportion", {}, {{"test", "fisher"}});
    expect(r.ok && plain(r) == "17/35",
           "Fisher's exact two-sided p-value for 3,1;1,3 is 17/35");
    expect(checkPassed(r, "check.prob_prop_margins") &&
               checkPassed(r, "check.prob_prop_symmetry"),
           "Fisher's table keeps its margins and is symmetric in the rows");
    r = run("prob_tests_proportion", {},
            {{"test", "fisher"}, {"alternative", "greater"}});
    expect(r.ok && plain(r) == "17/70", "the Fisher upper tail is 17/70");
    r = run("prob_tests_proportion", {},
            {{"test", "fisher"}, {"alternative", "less"}});
    expect(r.ok && plain(r) == "69/70", "the Fisher lower tail is 69/70");

    r = run("prob_tests_proportion", {},
            {{"test", "mcnemar"}, {"discordant", "12,3"}});
    expect(r.ok && plain(r) == "9/256",
           "McNemar's exact p-value for 12 and 3 is 9/256");
    expect(checkPassed(r, "check.prob_prop_tail_pair") &&
               checkPassed(r, "check.prob_prop_symmetry"),
           "the McNemar tails add to one plus the point mass, and swap");
    r = run("prob_tests_proportion", {},
            {{"test", "mcnemar"}, {"discordant", "5,5"}});
    expect(r.ok && plain(r) == "1", "equal discordant counts give p = 1");
    r = run("prob_tests_proportion", {},
            {{"test", "mcnemar"}, {"discordant", "12,3"},
             {"alternative", "greater"}});
    expect(r.ok && plain(r) == "9/512",
           "the one-sided McNemar upper tail is 9/512");

    // Refusals.
    r = run("prob_tests_proportion", {}, {{"test", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown proportion test is refused");
    r = run("prob_tests_proportion", {},
            {{"successes", "5"}, {"n", "4"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "more successes than trials is refused");
    r = run("prob_tests_proportion", {}, {{"p0", "0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "p0 = 0 is outside the parameter space");
    r = run("prob_tests_proportion", {},
            {{"test", "fisher"}, {"table", "1,2;3"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a Fisher table needs four cells");
    r = run("prob_tests_proportion", {},
            {{"test", "fisher"}, {"table", "1,2;3,-1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative Fisher cell is refused");
    r = run("prob_tests_proportion", {},
            {{"test", "mcnemar"}, {"discordant", "0,0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "McNemar needs at least one discordant pair");
    r = run("prob_tests_proportion", {},
            {{"test", "binomial_exact"}, {"successes", "1"}, {"n", "61"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "the exact binomial test is capped at 60 trials");
    r = run("prob_tests_proportion", {}, {{"alpha", "1.5"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "alpha outside (0, 1) is refused");
    r = run("prob_tests_proportion", {},
            {{"test", "two_proportion"}, {"successes", "0"}, {"n", "10"},
             {"successes2", "0"}, {"n2", "10"}});
    expect(!r.ok && r.errorCode == "not_evaluable",
           "two all-zero samples have no pooled variance");

    // ------------------------------------------------ multiple regression
    r = run("prob_regression_multiple");
    expect(r.ok && !r.closedForm && r.hasNumeric,
           "the regression answers numerically, not as a closed form");
    expect(plain(r).rfind("b = (0.175, -0.05, 0.2)", 0) == 0,
           "the design 1,2 .. 5,4 with y = 0,1,1,0,1,0,1,1 gives b = (0.175, -0.05, 0.2)");
    expectNear(r.numericValue, 0.1866666667, 1e-8,
               "the multiple regression R^2 is 0.1867");
    expect(r.steps.size() >= 5,
           "the fit reports the model, coefficients, quality, F and residuals");
    expect(checkPassed(r, "check.reg_normal_equations") &&
               checkPassed(r, "check.reg_residual_sum") &&
               checkPassed(r, "check.reg_r_squared"),
           "the coefficients solve the normal equations and the residuals sum to zero");
    expect(hasFn(r, "adjusted R^2 = -0.138667"),
           "the adjusted R^2 is reported for the five residual degrees of freedom");

    r = run("prob_regression_multiple", {}, {{"task", "tests"}});
    expect(r.ok && !r.closedForm &&
               plain(r).find("t-tests for 3 coefficients with df = 5") == 0,
           "the coefficient tests answer with the t-table");
    expect(r.steps.size() >= 4 && hasFn(r, "critical t = 2.57058"),
           "df = 5 at alpha = 0.05 gives the critical t = 2.5706");
    expect(checkPassed(r, "check.reg_se_positive") &&
               checkPassed(r, "check.reg_t_statistic"),
           "every standard error is positive and t = b/se holds");

    r = run("prob_regression_multiple", {}, {{"task", "vif"}});
    expect(r.ok && checkPassed(r, "check.reg_vif"),
           "the default design is not collinear and every VIF is at least one");
    r = run("prob_regression_multiple", {},
            {{"task", "vif"}, {"x", "1,2;2,4;3,6;4,8;5,10"},
             {"y", "1,2,3,4,5"}});
    expect(!r.ok && r.errorCode == "not_evaluable",
           "an exactly collinear design has an undefined VIF");

    r = run("prob_regression_multiple", {}, {{"task", "poly"}});
    expect(r.ok && r.hasNumeric,
           "the polynomial fit answers numerically");
    expect(plain(r).rfind("b = (0.166667, 0.25, -0.0277778)", 0) == 0,
           "the quadratic fit of the default data is 1/6 + x/4 - x^2/36");
    expectNear(r.numericValue, 0.0518518519, 1e-8,
               "the quadratic R^2 is 0.0519");
    expect(checkPassed(r, "check.reg_polynomial_fit"),
           "the polynomial residual is orthogonal to every power of x");

    r = run("prob_regression_multiple", {}, {{"task", "poly"}, {"degree", "3"}});
    expect(r.ok && plain(r).rfind("b = (-2.83333, 4.25, -1.52778, 0.166667)", 0) == 0,
           "the cubic fit adds the x^3 term");
    expect(checkPassed(r, "check.reg_r_squared"),
           "the cubic R^2 also stays inside [0, 1]");

    r = run("prob_regression_multiple", {}, {{"task", "logistic"}});
    expect(r.ok && r.hasNumeric,
           "the logistic fit answers numerically through IRLS");
    expect(plain(r).rfind("b = (-1.62866, -0.258109, 1.01282)", 0) == 0,
           "the logistic coefficients are the IRLS fixed point");
    expectNear(r.numericValue, 8.9662751, 1e-6,
               "the logistic deviance is 8.9663");
    expect(checkPassed(r, "check.reg_logistic_gradient") &&
               checkPassed(r, "check.reg_logistic_deviance"),
           "the logistic score equations vanish and the deviance is non-negative");
    expect(hasWarning(r, "warning.reg_logistic_numeric"),
           "the iterative logistic fit says it is numeric");

    // Refusals.
    r = run("prob_regression_multiple", {}, {{"task", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown regression task is refused");
    r = run("prob_regression_multiple", {}, {{"x", "1,2;3"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a ragged design matrix is refused");
    r = run("prob_regression_multiple", {},
            {{"y", "1,2,3,4,5,6,7,8,9"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a response whose length differs from the design is refused");
    r = run("prob_regression_multiple", {},
            {{"x", "1;2"}, {"y", "1,2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "two observations cannot fit an intercept and a slope");
    r = run("prob_regression_multiple", {}, {{"task", "poly"}, {"degree", "0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a polynomial of degree zero is refused");
    r = run("prob_regression_multiple", {},
            {{"task", "logistic"}, {"y", "0,1,2,0,1,0,1,1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "the logistic response must be binary");
    r = run("prob_regression_multiple", {},
            {{"task", "logistic"}, {"y", "0,0,0,0,0,0,0,0"}});
    expect(!r.ok && r.errorCode == "not_evaluable",
           "an all-zero logistic response has no finite MLE");

    // ------------------------------------------------------------ conditioning
    r = run("prob_bayes");
    expect(r.ok, "Bayes runs");
    expect(plain(r).find("P(H1|E)") != std::string::npos,
           "Bayes reports the posterior");
    expect(r.closedForm, "Bayes is exact");

    r = run("prob_total");
    expect(r.ok && plain(r) == "4/15", "P(E) = 4/15");

    // Sequential evidence: each round reweights the posterior, and the last
    // answer must agree with the one-shot product of the likelihoods.
    r = run("prob_bayes", {},
            {{"evidence", "1/5,1/4,1/2;1/2,1/3,1/6"}});
    expect(r.ok, "sequential Bayes runs");
    expect(plain(r).find("P(H1|E1) = 3/8") != std::string::npos,
           "the first round reports its posterior");
    expect(plain(r).find("P(E2|E1) = 11/32") != std::string::npos,
           "the second round reports the conditional evidence");
    expect(plain(r).find("P(H1|E1,E2) = 6/11") != std::string::npos,
           "the second round updates to the joint posterior");
    expect(!plain(r).empty() && r.closedForm, "sequential Bayes stays exact");
    expect(checkPassed(r, "check.sequential_update_matches_joint"),
           "the sequential posterior equals the joint-likelihood form");

    r = run("prob_bayes", {}, {{"evidence", "1/5,1/4,1/2"}});
    expect(plain(r) ==
               "P(H1|E) = 3/8, P(H2|E) = 5/16, P(H3|E) = 5/16",
           "a one-round evidence list matches the likelihoods field");

    r = run("prob_bayes", {}, {{"evidence", "1/2,1/3,1/6"}});
    expect(plain(r).find("P(H1|E) = 9/14") != std::string::npos,
           "a single evidence round uses the new likelihoods");

    r = run("prob_bayes", {},
            {{"evidence", "1/5,1/4,1/2;1/2,1/3,1/6;1/2,1/2,1/2"}});
    expect(plain(r).find("P(H1|E1,E2,E3) = 6/11") != std::string::npos,
           "a neutral third round leaves the posterior unchanged");

    r = run("prob_bayes", {}, {{"evidence", "1/5,1/4"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a ragged evidence row is refused");
    r = run("prob_bayes", {}, {{"evidence", "1/5,1/4,1/2;"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty trailing evidence round is refused");
    r = run("prob_bayes", {}, {{"evidence", "2,1/4,1/2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a likelihood above one is refused");
    r = run("prob_bayes", {}, {{"evidence", "0,0,0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "evidence with zero probability is refused");

    r = run("prob_total", {},
            {{"evidence", "1/5,1/4,1/2;1/2,1/3,1/6"}});
    expect(r.ok && plain(r) == "11/120",
           "the evidence sequence multiplies the branch probabilities");
    r = run("prob_total", {}, {{"evidence", "1/5,1/4,1/2"}});
    expect(r.ok && plain(r) == "4/15",
           "a one-round total matches the likelihoods field");
    r = run("prob_total", {},
            {{"evidence", "1/5,1/4,1/2;0,0,0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a zero-probability round cannot be conditioned on");

    // ------------------------------------------------- discrete distributions
    r = run("prob_binomial");
    expect(r.ok && plain(r) == "63/256", "Binomial(10,1/2) pmf at 5");
    r = run("prob_binomial", {{"n", 10}, {"k", 5}}, {{"kind", "cdf"}});
    expect(r.ok && plain(r) == "319/512", "Binomial(10,1/2) cdf at 5");
    // A JSON number for p must be read, not replaced by the default 1/2.
    r = run("prob_binomial", {{"n", 10}, {"k", 3}, {"p", 0.4}});
    expect(r.ok && plain(r) == "419904/1953125",
           "a numeric p parameter is honoured");

    r = run("prob_geometric", {{"k", 5}});
    expect(r.ok && plain(r) == "16/243", "Geometric(1/3) pmf at 5");
    r = run("prob_geometric", {{"k", 5}}, {{"p", "2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a geometric probability above one is refused");
    // The old parser multiplied by 1e9 and rounded: 1e-10 became zero.
    r = run("prob_geometric", {{"k", 1}}, {{"p", "0.0000000001"}});
    expect(r.ok && plain(r) == "1/10000000000",
           "a probability below 1e-9 stays exact");
    r = run("prob_geometric", {{"k", 1}},
            {{"p", "0.0000000001"}, {"kind", "cdf"}});
    expect(r.ok && plain(r) == "1/10000000000",
           "the first-term geometric cdf equals its pmf");

    r = run("prob_negbinom", {{"failures", 4}, {"successes", 2}});
    expect(r.ok && plain(r) == "5/64", "Negative binomial pmf");

    r = run("prob_hypergeometric");
    expect(r.ok, "Hypergeometric pmf runs");
    expect(r.closedForm, "Hypergeometric pmf is exact");

    // Exact rationals are int64: once the PMF no longer fits, the workbench
    // must answer numerically instead of failing.
    r = run("prob_geometric", {{"k", 40}});
    expect(r.ok && !r.closedForm && r.hasNumeric, "geometric k=40 falls back to numeric");
    expectNear(r.numericValue, 4.521886341908304e-08, 1e-10,
               "geometric(1/3) pmf at 40");

    r = run("prob_binomial", {{"n", 200}, {"k", 100}}, {{"kind", "cdf"}});
    expect(r.ok && !r.closedForm && r.hasNumeric, "binomial cdf n=200 is numeric");
    expectNear(r.numericValue, 0.5281742395046048, 1e-9, "binomial cdf n=200 k=100");

    r = run("prob_negbinom", {{"failures", 100}, {"successes", 2}});
    expect(r.ok && !r.closedForm, "negative binomial failure count stays numeric");
    expectNear(r.numericValue, 2.7602788564951636e-17, 1e-9,
               "negative binomial(100 failures, 2 successes)");

    // The two discrete laws that previously offered only a PMF now answer a
    // CDF.  A finite sum of rational terms stays exact while its denominator
    // fits, and only the long tail drops to the incomplete beta.
    r = run("prob_negbinom", {{"failures", 4}, {"successes", 2}},
            {{"kind", "cdf"}});
    expect(r.ok && r.closedForm && plain(r) == "57/64",
           "negative binomial cdf at 4 failures is exact");
    r = run("prob_hypergeometric",
            {{"population", 50}, {"successes", 10}, {"draws", 5}, {"k", 2}},
            {{"kind", "cdf"}});
    expect(r.ok && r.closedForm && plain(r) == "504127/529690",
           "hypergeometric cdf at 2 successes is exact");
    r = run("prob_hypergeometric",
            {{"population", 1000000}, {"successes", 500000},
             {"draws", 100000}, {"k", 50000}},
            {{"kind", "cdf"}});
    expect(r.ok && !r.closedForm, "a long hypergeometric tail stays numeric");
    expectNear(r.numericValue, 0.5013298045, 1e-6,
               "hypergeometric cdf for a long tail");

    // A million trials is inside the log-space range: neither the coefficient
    // nor the density underflows.
    r = run("prob_binomial", {{"n", 1000000}, {"k", 500000}},
            {{"kind", "cdf"}});
    expectNear(r.numericValue, 0.5003989426, 1e-9,
               "binomial cdf with a million trials");
    r = run("prob_binomial", {{"n", 1000000}, {"k", 500000}});
    expectNear(r.numericValue, 0.0007978843608, 1e-12,
               "binomial pmf at the mean with a million trials");

    // The normal approximation is the textbook bridge to the continuous law;
    // the continuity correction moves the boundary by half a lattice step.
    r = run("prob_binomial", {{"n", 10}, {"k", 5}},
            {{"p", "1/2"}, {"kind", "normal_approx"}});
    expectNear(r.numericValue, 0.624085183, 1e-9,
               "binomial normal approximation with correction");
    r = run("prob_binomial", {{"n", 10}, {"k", 5}},
            {{"p", "1/2"}, {"kind", "normal_approx"},
             {"correction", "false"}});
    expectNear(r.numericValue, 0.5, 1e-12,
               "switching the correction off removes the half step");
    r = run("prob_binomial", {{"n", 10}, {"k", 5}},
            {{"p", "1/2"}, {"kind", "normal_approx"}, {"tail", "upper"}});
    expectNear(r.numericValue, 0.624085183, 1e-9,
               "the upper tail uses the symmetric boundary");
    r = run("prob_binomial", {{"n", 10}, {"k", 5}},
            {{"p", "0"}, {"kind", "normal_approx"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a degenerate normal approximation is refused");

    // Evaluating the PMF in log space keeps a large case finite: the binomial
    // coefficient C(1499, 750) is about 1e449, which overflows a double while
    // the probability itself is an ordinary 0.0103.
    r = run("prob_negbinom", {{"failures", 750}, {"successes", 750}},
            {{"p", "1/2"}});
    expect(r.ok && !r.closedForm && r.hasNumeric,
           "a large negative-binomial PMF stays numeric");
    expectNear(r.numericValue, 0.010298928756, 1e-9,
               "negative binomial(750 failures, 750 successes)");

    r = run("prob_hypergeometric", {{"population", 1000}, {"successes", 500},
                                    {"draws", 100}, {"k", 50}});
    expect(r.ok, "hypergeometric with a large population runs");
    expectNear(r.numericValue, 0.0838920920928312, 1e-9,
               "hypergeometric(1000,500,100,50)");

    r = run("prob_poisson");
    expect(r.ok && !r.closedForm, "Poisson pmf is numeric");
    expectNear(r.numericValue, 0.2137630172, 1e-8, "Poisson(2.5) pmf at 3");
    r = run("prob_poisson", {{"k", 3}}, {{"kind", "cdf"}});
    expectNear(r.numericValue, 0.7575761331, 1e-8, "Poisson(2.5) cdf at 3");
    // The CDF goes through the incomplete gamma, not a sum over k terms, so a
    // count of one thousand still answers in one evaluation.
    r = run("prob_poisson", {{"k", 1000}, {"lambda", 1000}}, {{"kind", "cdf"}});
    expectNear(r.numericValue, 0.5084093672, 1e-9,
               "Poisson(1000) cdf at 1000");
    r = run("prob_poisson", {{"k", 3}, {"lambda", 2.5}},
            {{"kind", "normal_approx"}});
    expectNear(r.numericValue, 0.7364553716, 1e-9,
               "Poisson normal approximation with correction");
    r = run("prob_poisson", {{"k", 3}, {"lambda", 2.5}},
            {{"kind", "normal_approx"}, {"correction", "false"},
             {"tail", "upper"}});
    expectNear(r.numericValue, 0.375914817, 1e-8,
               "the uncorrected upper tail starts at k");
    r = run("prob_poisson", {{"k", 3}, {"lambda", 2.5}},
            {{"kind", "normal_approx"}, {"correction", "maybe"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown correction setting is refused");

    // Survival is the strict upper tail, and the moments are the closed forms
    // for each family rather than a numeric sum of the PMF.
    r = run("prob_binomial", {{"n", 10}, {"k", 6}},
            {{"p", "1/2"}, {"kind", "survival"}});
    expect(r.ok && r.closedForm && plain(r) == "11/64",
           "binomial survival P(X > 6) = 11/64");
    r = run("prob_binomial", {{"n", 10}}, {{"p", "1/2"}, {"kind", "mean"}});
    expect(r.ok && r.closedForm && plain(r) == "5", "binomial mean is n p");
    r = run("prob_binomial", {{"n", 10}},
            {{"p", "1/2"}, {"kind", "variance"}});
    expect(r.ok && r.closedForm && plain(r) == "5/2",
           "binomial variance is n p (1-p)");

    r = run("prob_geometric", {{"k", 5}},
            {{"p", "1/3"}, {"kind", "survival"}});
    expect(r.ok && r.closedForm && plain(r) == "32/243",
           "geometric survival P(X > 5) = (1-p)^5");
    r = run("prob_geometric", {}, {{"p", "1/3"}, {"kind", "mean"}});
    expect(r.ok && r.closedForm && plain(r) == "3", "geometric mean is 1/p");
    r = run("prob_geometric", {}, {{"p", "1/3"}, {"kind", "variance"}});
    expect(r.ok && r.closedForm && plain(r) == "6",
           "geometric variance is (1-p)/p^2");

    r = run("prob_negbinom", {{"failures", 4}, {"successes", 2}},
            {{"p", "1/2"}, {"kind", "survival"}});
    expect(r.ok && r.closedForm && plain(r) == "7/64",
           "negative binomial survival at 4 failures");
    r = run("prob_negbinom", {{"successes", 2}},
            {{"p", "1/2"}, {"kind", "mean"}});
    expect(r.ok && r.closedForm && plain(r) == "2",
           "negative binomial mean is r(1-p)/p");
    r = run("prob_negbinom", {{"successes", 2}},
            {{"p", "1/2"}, {"kind", "variance"}});
    expect(r.ok && r.closedForm && plain(r) == "4",
           "negative binomial variance is r(1-p)/p^2");

    r = run("prob_hypergeometric",
            {{"population", 50}, {"successes", 10}, {"draws", 5}, {"k", 3}},
            {{"kind", "survival"}});
    expect(r.ok && r.closedForm && plain(r) == "309/75670",
           "hypergeometric survival at 3 successes");
    r = run("prob_hypergeometric",
            {{"population", 50}, {"successes", 10}, {"draws", 5}},
            {{"kind", "mean"}});
    expect(r.ok && r.closedForm && plain(r) == "1",
           "hypergeometric mean is n K/N");
    r = run("prob_hypergeometric",
            {{"population", 50}, {"successes", 10}, {"draws", 5}},
            {{"kind", "variance"}});
    expect(r.ok && r.closedForm && plain(r) == "36/49",
           "hypergeometric variance includes the finite-population factor");

    r = run("prob_poisson", {{"k", 3}},
            {{"lambda", "2.5"}, {"kind", "survival"}});
    expectNear(r.numericValue, 0.2424238669, 1e-9,
               "Poisson survival P(X > 3)");
    r = run("prob_poisson", {}, {{"lambda", "2.5"}, {"kind", "mean"}});
    expectNear(r.numericValue, 2.5, 1e-12, "Poisson mean is lambda");
    r = run("prob_poisson", {}, {{"lambda", "2.5"}, {"kind", "variance"}});
    expectNear(r.numericValue, 2.5, 1e-12, "Poisson variance is lambda");

    r = run("prob_binomial", {{"n", 1000000}, {"k", 300000}},
            {{"p", "0.3"}, {"kind", "survival"}});
    expectNear(r.numericValue, 0.4995066805, 1e-9,
               "the large binomial survival uses the incomplete beta");
    r = run("prob_poisson", {}, {{"kind", "median"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown distribution kind is refused");

    // Counts are narrowed to int and feed exact coefficients; an out-of-range
    // request is refused instead of being truncated into a different problem.
    r = run("prob_poisson", {{"k", 5e18}, {"lambda", 2.5}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unrepresentable Poisson count is refused");
    r = run("prob_hypergeometric", {{"population", 5e9}, {"successes", 10},
                                    {"draws", 5}, {"k", 2}});
    expect(!r.ok && r.errorCode == "number_too_large",
           "an unrepresentable hypergeometric population is refused");
    r = run("prob_negbinom", {{"failures", 4}, {"successes", 5e9}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unrepresentable success count is refused");

    // ----------------------------------------------- continuous distributions
    r = run("prob_normal");
    expect(r.ok && !r.closedForm, "Normal cdf is numeric");
    expectNear(r.numericValue, 0.8413447461, 1e-9, "Phi(1)");

    r = run("prob_normal", {{"x", 0.975}}, {{"kind", "quantile"}});
    expectNear(r.numericValue, 1.9599639845, 1e-6, "Phi^-1(0.975)");

    r = run("prob_gamma", {{"x", 2}, {"shape", 3}, {"rate", 2}});
    expectNear(r.numericValue, 0.7618966944, 1e-8, "Gamma(3,2) cdf at 2");

    r = run("prob_beta", {{"x", 0.4}, {"a", 2}, {"b", 3}});
    expectNear(r.numericValue, 0.5248, 1e-9, "Beta(2,3) cdf at 0.4");

    r = run("prob_chi2", {{"x", 3.5}, {"df", 4}});
    expectNear(r.numericValue, 0.5221216555, 1e-8, "chi2(4) cdf at 3.5");

    r = run("prob_t", {{"x", 1.5}, {"df", 10}});
    expectNear(r.numericValue, 0.9177463368, 1e-6, "t(10) cdf at 1.5");

    r = run("prob_f", {{"x", 2}, {"df1", 5}, {"df2", 10}});
    expectNear(r.numericValue, 0.8358050491, 1e-8, "F(5,10) cdf at 2");

    // pdf and quantile are the same selector the normal workbench already
    // offers, wired to the density and inverse CDF of every continuous law.
    r = run("prob_gamma", {{"x", 2}, {"shape", 3}, {"rate", 2}},
            {{"kind", "pdf"}});
    expectNear(r.numericValue, 0.2930502222, 1e-8, "Gamma(3,2) pdf at 2");
    r = run("prob_gamma", {{"x", 0.95}, {"shape", 3}, {"rate", 2}},
            {{"kind", "quantile"}});
    expectNear(r.numericValue, 3.1478968114, 1e-6, "Gamma(3,2) 95% quantile");
    r = run("prob_beta", {{"x", 0.4}, {"a", 2}, {"b", 3}},
            {{"kind", "pdf"}});
    expectNear(r.numericValue, 1.728, 1e-9, "Beta(2,3) pdf at 0.4");
    r = run("prob_beta", {{"x", 0.95}, {"a", 2}, {"b", 3}},
            {{"kind", "quantile"}});
    expectNear(r.numericValue, 0.7513953743, 1e-8, "Beta(2,3) 95% quantile");
    r = run("prob_chi2", {{"x", 3.5}, {"df", 4}}, {{"kind", "pdf"}});
    expectNear(r.numericValue, 0.1520522005, 1e-8, "chi2(4) pdf at 3.5");
    r = run("prob_chi2", {{"x", 0.95}, {"df", 4}}, {{"kind", "quantile"}});
    expectNear(r.numericValue, 9.487729037, 1e-6, "chi2(4) 95% quantile");
    r = run("prob_t", {{"x", 1.5}, {"df", 10}}, {{"kind", "pdf"}});
    expectNear(r.numericValue, 0.1274447943, 1e-8, "t(10) pdf at 1.5");
    r = run("prob_t", {{"x", 0.975}, {"df", 10}}, {{"kind", "quantile"}});
    expectNear(r.numericValue, 2.228138852, 1e-6, "t(10) 97.5% quantile");
    r = run("prob_f", {{"x", 2}, {"df1", 5}, {"df2", 10}},
            {{"kind", "pdf"}});
    expectNear(r.numericValue, 0.1620057422, 1e-8, "F(5,10) pdf at 2");
    r = run("prob_f", {{"x", 0.95}, {"df1", 5}, {"df2", 10}},
            {{"kind", "quantile"}});
    expectNear(r.numericValue, 3.3258345304, 1e-6, "F(5,10) 95% quantile");

    // Every continuous law offers the survival function, its moments, the MGF
    // where it exists and an interval probability.
    r = run("prob_normal", {{"x", 1}}, {{"kind", "survival"}});
    expectNear(r.numericValue, 0.1586552539, 1e-9, "normal survival at 1");
    r = run("prob_normal", {{"x", 1}, {"lower", -1}, {"upper", 1}},
            {{"kind", "interval"}});
    expectNear(r.numericValue, 0.6826894921, 1e-9, "normal P(-1 < X < 1)");
    r = run("prob_normal", {}, {{"kind", "mean"}});
    expectNear(r.numericValue, 0, 1e-12, "normal mean");
    r = run("prob_normal", {}, {{"kind", "variance"}});
    expectNear(r.numericValue, 1, 1e-12, "normal variance");
    r = run("prob_normal", {{"t", 0.1}}, {{"kind", "mgf"}});
    expectNear(r.numericValue, 1.005012521, 1e-9, "normal MGF at 0.1");

    r = run("prob_gamma", {{"x", 2}, {"shape", 3}, {"rate", 2}},
            {{"kind", "survival"}});
    expectNear(r.numericValue, 0.2381033056, 1e-9, "gamma survival at 2");
    r = run("prob_gamma", {{"shape", 3}, {"rate", 2}}, {{"kind", "mean"}});
    expectNear(r.numericValue, 1.5, 1e-12, "gamma mean");
    r = run("prob_gamma", {{"shape", 3}, {"rate", 2}}, {{"kind", "variance"}});
    expectNear(r.numericValue, 0.75, 1e-12, "gamma variance");
    r = run("prob_gamma", {{"shape", 3}, {"rate", 2}, {"t", 0.1}},
            {{"kind", "mgf"}});
    expectNear(r.numericValue, 1.16635078, 1e-8, "gamma MGF at 0.1");
    r = run("prob_gamma", {{"shape", 3}, {"rate", 2}, {"t", 3}},
            {{"kind", "mgf"}});
    expect(!r.ok && r.errorCode == "prob.mgf_diverges",
           "a gamma MGF beyond the rate diverges");

    r = run("prob_beta", {{"x", 0.4}, {"a", 2}, {"b", 3}},
            {{"kind", "survival"}});
    expectNear(r.numericValue, 0.4752, 1e-9, "beta survival at 0.4");
    r = run("prob_beta", {{"x", 0.4}, {"a", 2}, {"b", 3}, {"lower", 0.2},
                           {"upper", 0.6}},
            {{"kind", "interval"}});
    expectNear(r.numericValue, 0.64, 1e-12, "beta interval probability");
    r = run("prob_beta", {{"a", 2}, {"b", 3}}, {{"kind", "mean"}});
    expectNear(r.numericValue, 0.4, 1e-12, "beta mean");
    r = run("prob_beta", {{"a", 2}, {"b", 3}}, {{"kind", "variance"}});
    expectNear(r.numericValue, 0.04, 1e-12, "beta variance");
    r = run("prob_beta", {{"a", 2}, {"b", 3}, {"t", 0.1}},
            {{"kind", "mgf"}});
    expectNear(r.numericValue, 1.041019349, 1e-8, "beta MGF by quadrature");

    r = run("prob_chi2", {{"x", 3.5}, {"df", 4}}, {{"kind", "survival"}});
    expectNear(r.numericValue, 0.4778783445, 1e-9, "chi-square survival");
    r = run("prob_chi2", {{"df", 4}}, {{"kind", "mean"}});
    expectNear(r.numericValue, 4, 1e-12, "chi-square mean");
    r = run("prob_chi2", {{"df", 4}}, {{"kind", "variance"}});
    expectNear(r.numericValue, 8, 1e-12, "chi-square variance");
    r = run("prob_chi2", {{"df", 4}, {"t", 0.1}}, {{"kind", "mgf"}});
    expectNear(r.numericValue, 1.5625, 1e-12, "chi-square MGF");

    r = run("prob_t", {{"df", 10}}, {{"kind", "mean"}});
    expectNear(r.numericValue, 0, 1e-12, "t mean");
    r = run("prob_t", {{"df", 10}}, {{"kind", "variance"}});
    expectNear(r.numericValue, 1.25, 1e-12, "t variance");
    r = run("prob_t", {{"x", 1}, {"df", 10}}, {{"kind", "survival"}});
    expectNear(r.numericValue, 0.1704465662, 1e-7, "t survival at 1");
    r = run("prob_t", {{"df", 1}}, {{"kind", "mean"}});
    expect(!r.ok && r.errorCode == "prob.moment_undefined",
           "the Cauchy mean is undefined");
    r = run("prob_t", {{"df", 10}}, {{"kind", "mgf"}});
    expect(!r.ok && r.errorCode == "prob.mgf_does_not_exist",
           "Student t has no MGF");

    r = run("prob_f", {{"df1", 5}, {"df2", 10}}, {{"kind", "mean"}});
    expectNear(r.numericValue, 1.25, 1e-12, "F mean");
    r = run("prob_f", {{"df1", 5}, {"df2", 10}}, {{"kind", "variance"}});
    expectNear(r.numericValue, 1.354166667, 1e-9, "F variance");
    r = run("prob_f", {{"df1", 5}, {"df2", 2}}, {{"kind", "mean"}});
    expect(!r.ok && r.errorCode == "prob.moment_undefined",
           "an F mean needs df2 > 2");
    r = run("prob_f", {{"df1", 5}, {"df2", 10}}, {{"kind", "mgf"}});
    expect(!r.ok && r.errorCode == "prob.mgf_does_not_exist",
           "the F MGF does not exist");

    r = run("prob_normal", {{"lower", 1}, {"upper", 1}},
            {{"kind", "interval"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty interval is refused");

    // A quantile at the end of the unit interval is a limit, not a number;
    // an unknown selector is a bad request, never silently a CDF.
    r = run("prob_gamma", {{"x", 0}}, {{"kind", "quantile"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a quantile at p = 0 is refused");
    r = run("prob_gamma", {{"x", 0.5}}, {{"kind", "density"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown continuous selector is refused");

    // -------------------------------------------------------------- statistics
    r = run("prob_describe");
    expect(r.ok, "describe runs");
    expect(plain(r).find("mean = 5") != std::string::npos, "mean is 5");
    expect(plain(r).find("median = 4.5") != std::string::npos, "median is 4.5");

    // A column pasted from a spreadsheet arrives with tabs and newlines, not
    // commas.  The same hand-typed list must parse.
    r = run("prob_describe", {}, {{"data", "2 4\t4\n4 5 5 7 9"}});
    expect(r.ok, "a whitespace-separated sample parses");
    expect(plain(r).find("mean = 5") != std::string::npos,
           "the pasted column has mean 5");
    expect(plain(r).find("n = 8") != std::string::npos,
           "the pasted column has eight observations");

    r = run("prob_describe", {}, {{"data", "5"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a single observation has no sample standard deviation");

    r = run("prob_describe", {}, {{"data", "5,5"}});
    expect(r.ok && plain(r).find("s = 0") != std::string::npos,
           "two equal observations have zero spread");
    expect(plain(r).find("five-number = [5, 5, 5, 5, 5]") != std::string::npos &&
               plain(r).find("skewness = undefined") != std::string::npos,
           "a constant sample has an ordered summary and undefined moments");
    expect(checkPassed(r, "check.values_are_consistent") &&
               checkPassed(r, "check.describe_histogram_total"),
           "the constant-sample certificates still pass");

    r = run("prob_describe");
    expect(r.ok &&
               plain(r).find("five-number = [2, 4, 4.5, 5.5, 9]") !=
                   std::string::npos,
           "the default sample has the five-number summary");
    expect(plain(r).find("IQR = 1.5") != std::string::npos &&
               plain(r).find("fences = [1.75, 7.75]") != std::string::npos,
           "the fences follow from the interquartile range");
    expect(plain(r).find("outliers = 1") != std::string::npos,
           "nine lies beyond the upper fence");
    expect(r.steps.size() == 5 && r.functions.size() == 5,
           "describe emits five steps and five tables");
    expect(r.functions[0].find("Outliers: 9") != std::string::npos,
           "the outlier value is listed");
    expect(r.functions[4].find("Histogram (fd, 5 bins)") != std::string::npos,
           "the histogram uses the requested rule");
    expect(checkPassed(r, "check.values_are_consistent") &&
               checkPassed(r, "check.describe_fences") &&
               checkPassed(r, "check.describe_z_scores") &&
               checkPassed(r, "check.describe_histogram_total"),
           "the descriptive certificates pass");

    r = run("prob_describe", {}, {{"data", "1,2,3,4,5"}, {"method", "weibull"}});
    expect(r.ok && plain(r).find("Q1 = 1.5") != std::string::npos &&
               plain(r).find("Q3 = 4.5") != std::string::npos,
           "the Weibull quantile definition is selectable");
    r = run("prob_describe", {}, {{"data", "1,2,3,4,5"}, {"method", "3"}});
    expect(r.ok && plain(r).find("median = 2") != std::string::npos,
           "numeric quantile types are accepted");
    r = run("prob_describe", {}, {{"data", "1,2,3,4,5"}, {"method", "nope"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown quantile definition is refused");
    r = run("prob_describe", {}, {{"data", "1,2,3,4,5"}, {"bin_rule", "nope"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown binning rule is refused");
    r = run("prob_describe",
            {}, {{"data", "1,2,3,4,5"}, {"bin_rule", "sturges"}});
    expect(r.ok && plain(r).find("histogram = 4 bins (sturges)") !=
                        std::string::npos,
           "Sturges chooses ceil(log2 n) + 1 bins");
    r = run("prob_describe", {}, {{"data", "1,2,3,4,5"}, {"bin_rule", "scott"}});
    expect(r.ok && plain(r).find("bins (scott)") != std::string::npos,
           "the Scott rule is available");

    r = run("prob_regression");
    expect(r.ok, "regression runs");
    expect(plain(r).find("0.6") != std::string::npos, "slope is 0.6");
    expect(hasFn(r, "normal equations: 5 b0 + 15 b1 = 20; 15 b0 + 55 b1 = 66"),
           "the normal equations are written out");
    expect(hasFn(r, "adjusted R^2 = 0.46666667"),
           "adjusted R^2 penalises the extra parameter");
    expect(hasFn(r,
                 "slope = 0.6, SE = 0.28284271, t = 2.1213203, "
                 "p = 0.12402706, 95% CI = [-0.30013175, 1.5001317]"),
           "the slope reports its standard error, t, p and interval");
    expect(hasFn(r,
                 "intercept = 2.2, SE = 0.93808315, t = 2.3452079, "
                 "p = 0.10074346, 95% CI = [-0.78539926, 5.1853993]"),
           "the intercept reports its inference");
    expect(hasFn(r,
                 "residuals: (1, 2, 2.8, -0.8) (2, 4, 3.4, 0.6) "
                 "(3, 5, 4, 1) (4, 4, 4.6, -0.6) (5, 5, 5.2, -0.2)"),
           "the residual table lists x, y, fitted and residual");
    expect(checkPassed(r, "check.regression_residuals_sum_zero") &&
               checkPassed(r, "check.regression_normal_equations") &&
               checkPassed(r, "check.regression_adj_r2_bounds"),
           "the regression certificates pass");
    expect(hasFn(r, "exact slope = 3/5") &&
               hasFn(r, "exact intercept = 11/5") &&
               hasFn(r, "exact R^2 = 3/5") &&
               checkPassed(r, "check.prob_regression_exact"),
           "rational data keeps exact regression coefficients");

    r = run("prob_regression", {}, {{"x0", "6"}});
    expect(hasFn(r,
                 "prediction at x0 = 6: fitted = 5.8, mean CI = "
                 "[2.8146007, 8.7853993], prediction interval = "
                 "[1.6750781, 9.9249219]"),
           "the prediction at x0 reports both intervals");

    r = run("prob_regression", {}, {{"x", "2,2,2,2"}, {"y", "1,2,3,4"}});
    expect(!r.ok && r.errorCode == "prob.collinear_design_matrix",
           "a constant predictor reports the collinear-design code");
    r = run("prob_regression", {}, {{"x0", "nope"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non-numeric prediction point is refused");

    r = run("prob_correlation");
    expect(r.ok && r.numericValue > 0.77 && r.numericValue < 0.78,
           "Pearson r is about 0.775");

    r = run("prob_ztest");
    expect(r.ok && r.numericValue >= 0.0 && r.numericValue <= 1.0,
           "z-test p-value is a probability");
    expect(hasFn(r, "effect size: large (Cohen's d = 3)") &&
               hasFn(r, "power (normal approximation) = 0.999999") &&
               hasFn(r, "required n for 80% power = 2"),
           "the z-test standardises by the known sigma and plans the sample");
    expect(checkPassed(r, "check.power_is_probability"),
           "the power estimate is a probability");

    r = run("prob_ttest");
    expect(r.ok, "one-sample t-test runs");
    expectNear(r.numericValue, 0.013237, 1e-5, "one-sample t-test p-value");
    expect(hasFn(r, "power (normal approximation) = 0.988775") &&
               hasFn(r, "required n for 80% power = 3"),
           "the one-sample t-test reports power and a sample size");

    r = run("prob_ttest2");
    expect(r.ok && r.numericValue >= 0.0 && r.numericValue <= 1.0,
           "two-sample t-test p-value");

    // Sidedness, variance models, pairing and the effect size are all visible
    // in the answer rather than implied by the default.
    r = run("prob_ttest", {}, {{"alternative", "greater"}});
    expectNear(r.numericValue, 0.0066177998, 1e-9,
               "the upper-tail t-test p-value is half the two-sided one");
    expect(hasFn(r, "alternative: greater (upper tail)") &&
               hasFn(r, "rejection region: t > 2.1318468"),
           "the rejection region follows the chosen side");
    expect(hasFn(r, "effect size: large (Cohen's d = 1.8973666)"),
           "Cohen's d uses the sample standard deviation");
    expect(hasFn(r, "Hedges' g = 1.379903"),
           "the small-sample effect size is corrected");
    expect(checkPassed(r, "check.p_value_matches_decision") &&
               checkPassed(r, "check.effect_size_sign_matches_statistic"),
           "the sided decision and effect-size certificates pass");

    r = run("prob_ttest", {}, {{"alternative", "less"}});
    expectNear(r.numericValue, 0.9933822, 1e-7,
               "the lower-tail p-value is the complementary tail");

    r = run("prob_ttest2");
    expect(hasFn(r, "method: Welch (unequal variances)") &&
               hasFn(r, "effect size: medium (Cohen's d = -0.63245553)"),
           "the two-sample default is Welch with a pooled effect size");
    expect(hasFn(r, "power (normal approximation) = 0.170075") &&
               hasFn(r, "required n per group for 80% power = 40"),
           "the two-sample power is planned per group");
    r = run("prob_ttest2", {},
            {{"data2", "2,4,5,4,5"}, {"method", "pooled"}});
    expectNear(r.numericValue, 0.2959993, 1e-7,
               "the pooled t-test uses n1+n2-2 degrees of freedom");
    expect(hasFn(r, "method: pooled (equal variances assumed)"),
           "the pooled model is named");
    r = run("prob_ttest2", {},
            {{"data2", "2,4,5,4,5"}, {"method", "paired"}});
    expectNear(r.numericValue, 0.089009343, 1e-8,
               "the paired t-test uses the differences");
    expect(hasFn(r, "method: paired (differences)") &&
               hasFn(r, "effect size: large (Cohen's d = -1)"),
           "the paired model reports the difference effect size");
    expect(hasFn(r, "power (normal approximation) = 0.608779") &&
               hasFn(r, "required n for 80% power = 8"),
           "pairing uses pairs, not pooled groups, for power");

    r = run("prob_ttest", {}, {{"alternative", "both"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown alternative is refused");
    r = run("prob_ttest", {{"alpha", 0.0}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a zero significance level is refused");
    r = run("prob_ttest2", {}, {{"method", "bayes"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown two-sample model is refused");
    r = run("prob_ttest2", {}, {{"method", "paired"}, {"data2", "2,3,4"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a paired test needs equal sample sizes");

    r = run("prob_chisq_gof");
    expect(r.ok, "chi-square goodness of fit runs");
    expectNear(r.numericValue, 1.7e-4, 1e-5, "goodness-of-fit p-value");
    expect(hasFn(r, "expected: 25 25 25 25") &&
               hasFn(r, "contributions: 9 1 1 9"),
           "the expected counts and cell contributions are listed");
    expect(checkPassed(r, "check.chisq_contributions_sum"),
           "the contributions add up to the statistic");

    r = run("prob_chisq_gof", {},
            {{"observed", "1,2,3,2"}, {"expected", "2,2,2,2"}});
    expect(r.ok && r.warnings.size() == 1 &&
               r.warnings[0] == "warning.prob_low_expected_count",
           "an expected count below five raises the small-count warning");

    r = run("prob_anova");
    expect(r.ok && r.numericValue < 0.01, "ANOVA detects the group shift");
    expect(hasFn(r, "SS between = 54, df = 2, MS = 27") &&
               hasFn(r, "SS within = 6, df = 6, MS = 1") &&
               hasFn(r, "SS total = 60, df = 8") &&
               hasFn(r, "group means: 2 5 8"),
           "the full ANOVA table lists sums of squares, degrees of freedom and means");
    expect(checkPassed(r, "check.anova_ss_decomposition") &&
               checkPassed(r, "check.anova_f_ratio"),
           "the ANOVA table certificates pass");

    // Tukey HSD: q = |mean difference| / sqrt(MSE/2 (1/n_i + 1/n_j)).
    r = run("prob_anova", {}, {{"posthoc", "tukey"}});
    expect(r.ok, "Tukey HSD runs after the F test");
    expect(hasFn(r, "Tukey 1 vs 2: diff = -3, SE = 0.57735027, "
                    "q = 5.1961524, p = 0.024229054, 95% CI = "
                    "[-5.5052357, -0.49476432]"),
           "the first pairwise comparison reports q, p and the interval");
    expect(hasFn(r, "Tukey 1 vs 3: diff = -6, SE = 0.57735027, "
                    "q = 10.392305, p = 0.00079422045, 95% CI = "
                    "[-8.5052357, -3.4947643]"),
           "the widest gap is the most significant comparison");
    expect(checkPassed(r, "check.tukey_critical_value") &&
               checkPassed(r, "check.tukey_p_values") &&
               checkPassed(r, "check.tukey_intervals"),
           "the Tukey certificates pass");

    r = run("prob_anova", {{"level", 0.9}}, {{"posthoc", "tukey"}});
    expect(r.ok && hasFn(r, "Tukey 1 vs 2: diff = -3, SE = 0.57735027, "
                            "q = 5.1961524, p = 0.024229054, 90% CI = "
                            "[-5.0544268, -0.9455732]"),
           "the family-wise level changes the Tukey interval");

    r = run("prob_anova", {}, {{"posthoc", "tukey"},
                               {"groups", "1,2,3,4;5,6,7,8"}});
    expect(r.ok && hasFn(r, "Tukey 1 vs 2: diff = -4, SE = 0.64549722, "
                            "q = 6.1967734, p = 0.0046592158, 95% CI = "
                            "[-6.2337147, -1.7662853]"),
           "unequal group sizes use their own standard error");

    r = run("prob_anova", {}, {{"posthoc", "bogus"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown post-hoc family is refused");
    r = run("prob_anova", {{"level", 1.2}}, {{"posthoc", "tukey"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a Tukey level outside (0, 1) is refused");

    r = run("prob_ci");
    expect(r.ok, "confidence interval runs");
    expect(plain(r).find("1.036") != std::string::npos, "lower bound ~1.037");
    expect(hasFn(r, "method: t interval (population sigma unknown, s estimates it)"),
           "the default mean interval explains why t is used");
    expect(hasFn(r, "df = 4"), "the t interval reports its degrees of freedom");
    expect(checkPassed(r, "check.ci_contains_estimate"),
           "the default interval contains the sample mean");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "mean"}, {"data", "1,2,3,4,5"}, {"sigma", "1"}});
    expect(r.ok && plain(r).find("2.1234775") != std::string::npos &&
               plain(r).find("3.8765225") != std::string::npos,
           "a known sigma selects the z interval");
    expect(hasFn(r, "method: z interval (population sigma = 1 is known)"),
           "the z interval shows the known sigma");
    expect(checkPassed(r, "check.ci_contains_estimate"),
           "the z interval contains the mean");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "proportion"}, {"successes", "8"}, {"n", "10"}});
    expect(r.ok && plain(r).find("0.49016247") != std::string::npos &&
               plain(r).find("0.94331785") != std::string::npos,
           "the Wilson interval matches the score formula");
    expect(hasFn(r, "method: Wilson score interval") &&
               checkPassed(r, "check.ci_probability_bounds"),
           "the Wilson interval reports its method and stays in [0, 1]");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "proportion"},
             {"successes", "8"},
             {"n", "10"},
             {"method", "wald"}});
    expect(r.ok && plain(r).find("0.55208199") != std::string::npos &&
               plain(r).find("1.047918") != std::string::npos,
           "the Wald interval uses the normal approximation");
    expect(!hasFn(r, "method: Wilson score interval"),
           "the Wald interval is labelled as Wald");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "proportion"},
             {"successes", "8"},
             {"n", "10"},
             {"method", "clopper_pearson"}});
    expect(r.ok && plain(r).find("0.44390454") != std::string::npos &&
               plain(r).find("0.97478927") != std::string::npos,
           "the Clopper-Pearson interval matches the beta quantiles");
    expect(checkPassed(r, "check.ci_probability_bounds"),
           "the exact proportion interval stays in [0, 1]");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "proportion"}, {"data", "1,1,1,0"}});
    expect(r.ok && plain(r).find("0.30064184") != std::string::npos,
           "a binary sample supplies the proportion interval inputs");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "proportion"},
             {"successes", "0"},
             {"n", "10"},
             {"method", "clopper_pearson"}});
    expect(r.ok && plain(r).find("[0,") != std::string::npos &&
               plain(r).find("0.30849711") != std::string::npos,
           "the exact interval at zero successes starts at zero");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "variance"}, {"data", "1,2,3,4,5"}});
    expect(r.ok && plain(r).find("0.8974013") != std::string::npos &&
               plain(r).find("20.643305") != std::string::npos,
           "the variance interval uses the chi-square quantiles");
    expect(checkPassed(r, "check.ci_contains_estimate"),
           "the variance interval contains s^2");

    r = run("prob_ci", {{"level", 0.95}},
            {{"parameter", "difference"},
             {"data", "1,2,3,4,5"},
             {"data2", "2,4,5,4,5"}});
    expect(r.ok && plain(r).find("-3.0852082") != std::string::npos &&
               plain(r).find("1.0852082") != std::string::npos,
           "the difference interval uses Welch's standard error");
    expect(hasFn(r, "method: Welch interval for the difference of means") &&
               checkPassed(r, "check.ci_contains_estimate"),
           "the difference interval reports Welch and contains the estimate");

    r = run("prob_ci", {}, {{"parameter", "median"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an unknown interval parameter is refused");
    r = run("prob_ci", {}, {{"sigma", "0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a zero known sigma is refused");
    r = run("prob_ci", {}, {{"parameter", "proportion"},
                            {"successes", "8"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "successes without trials are refused");
    r = run("prob_ci", {}, {{"parameter", "proportion"}, {"data", "1,2,0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non-binary proportion sample is refused");

    r = run("prob_markov");
    expect(r.ok, "Markov chain runs");
    expect(plain(r).find("2/5") != std::string::npos &&
               plain(r).find("3/5") != std::string::npos,
           "stationary distribution is (2/5, 3/5)");
    expect(r.closedForm, "stationary distribution is exact");
    expect(hasFn(r, "closed classes: {0,1} period 1"),
           "the chain is one aperiodic closed class");
    expect(checkPassed(r, "check.markov_period_positive"),
           "the reported period divides the class size");

    r = run("prob_markov", {}, {{"matrix", "0,1;1,0"}});
    expect(r.ok && hasFn(r, "closed classes: {0,1} period 2"),
           "a two-cycle has period two");

    r = run("prob_markov", {}, {{"steps", "2"}});
    expect(r.ok && hasFn(r, "P^2: 5/12, 7/12; 7/18, 11/18"),
           "the two-step transition matrix is exact");
    expect(checkPassed(r, "check.markov_power_stochastic"),
           "every row of the power is a distribution");

    r = run("prob_markov", {}, {{"initial", "1/2,1/2"}, {"steps", "3"}});
    expect(r.ok && plain(r) == "distribution after 3 steps = (173/432, 259/432)",
           "an initial distribution is evolved exactly");
    expect(checkPassed(r, "check.markov_initial_stochastic"),
           "the evolved distribution stays a distribution");

    r = run("prob_markov", {}, {{"matrix", "1,0,0;1/2,0,1/2;0,0,1"}});
    expect(r.ok, "an absorbing chain runs");
    expect(hasFn(r, "absorbing states: 0 2") &&
               hasFn(r, "transient states: 1") &&
               hasFn(r, "expected visits: 1") &&
               hasFn(r, "absorption probabilities: 1/2, 1/2") &&
               hasFn(r, "expected steps to absorption: 1"),
           "the absorption quantities are exact");
    expect(checkPassed(r, "check.markov_absorption_rows_sum_one"),
           "absorption probabilities sum to one");

    r = run("prob_markov", {}, {{"steps", "-1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative step count is refused");
    r = run("prob_markov", {}, {{"initial", "1,0,1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an initial vector of the wrong length is refused");
    r = run("prob_markov", {}, {{"initial", "1,1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an initial vector that is not a distribution is refused");

    r = run("prob_mgf", {{"n", 2}});
    expect(r.ok && r.closedForm, "binomial MGF is exact");
    expect(r.solutionLatex.find("t") != std::string::npos,
           "the MGF is a function of t");
    expect(checkPassed(r, "check.definition_applies"),
           "the MGF takes the value 1 at t = 0");

    // ------------------------------------------- number theory and relations
    r = run("discrete_isprime", {{"n", 97}});
    expect(r.ok && plain(r) == "97 is prime", "97 is prime");
    r = run("discrete_isprime", {{"n", 91}});
    expect(r.ok && plain(r) == "91 is not prime", "91 is composite");

    r = run("discrete_isprime", {{"n", 561}});
    expect(r.ok && plain(r) == "561 is not prime",
           "561 is composite");
    expect(hasFn(r, "witness_base = 3") &&
               checkPassed(r, "check.discrete_isprime_witness"),
           "the smallest factor witnesses compositeness");
    r = run("discrete_isprime", {{"n", 1000000007.0}});
    expect(r.ok && plain(r) == "1000000007 is prime",
           "1000000007 is prime");
    expect(std::none_of(r.functions.begin(), r.functions.end(),
                        [](const std::string& entry) {
                            return entry.rfind("witness_base =", 0) == 0;
                        }),
           "a prime has no witness base");
    expect(hasFn(r, "range = 0 <= n <= 9223372036854775807"),
           "the 64-bit input limit is printed");

    r = run("discrete_factorize", {{"n", 360}});
    expect(r.ok && plain(r) == "360 = 2^3 * 3^2 * 5",
           "360 factors into primes");
    expect(checkPassed(r, "check.discrete_factorize_product") &&
               checkPassed(r, "check.discrete_factorize_prime_factors"),
           "the factorization certificates pass");
    r = run("discrete_factorize", {{"n", 561}});
    expect(r.ok && hasFn(r, "carmichael = yes"),
           "561 is flagged as a Carmichael number");
    r = run("discrete_factorize", {{"n", 1000000007.0}});
    expect(r.ok && hasFn(r, "prime_input = yes"),
           "a prime input is reported as such");
    // A typed integer keeps its full 64-bit value through the text path.
    r = run("discrete_isprime", {}, {{"n", "2305843009213693951"}});
    expect(r.ok && plain(r) == "2305843009213693951 is prime",
           "2^61 - 1 is prime when typed exactly");
    expect(std::none_of(r.functions.begin(), r.functions.end(),
                        [](const std::string& entry) {
                            return entry.rfind("witness_base =", 0) == 0;
                        }),
           "the exact prime has no witness base");
    r = run("discrete_factorize", {}, {{"n", "2305843009213693951"}});
    expect(r.ok && hasFn(r, "prime_input = yes"),
           "the exact prime input is reported as such");
    r = run("discrete_factorize", {{"n", 1}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "one has no prime factorization");

    r = run("discrete_phi", {{"n", 36}});
    expect(r.ok && r.closedForm && plain(r) == "12", "phi(36) = 12");
    r = run("discrete_phi", {{"n", 0}});
    expect(!r.ok && r.errorCode == "bad_arguments", "phi(0) is refused");

    r = run("discrete_relation", {}, {{"matrix", "1,0;0,1"}});
    expect(r.ok && plain(r).find("equivalence relation") != std::string::npos,
           "the diagonal relation is an equivalence");
    expect(hasFn(r, "transitive_closure = [[1, 0], [0, 1]]"),
           "the diagonal relation is already closed");
    expect(hasFn(r, "equivalence_classes = {0}, {1}"),
           "the diagonal relation has singleton classes");
    expect(checkPassed(r, "check.discrete_relation_closure_contains_input") &&
               checkPassed(r, "check.discrete_relation_closure_transitive") &&
               checkPassed(r, "check.discrete_relation_flags_match"),
           "the relation certificates pass");

    r = run("discrete_relation", {}, {{"matrix", "1,1;0,1"}});
    expect(r.ok && plain(r).find("total order") != std::string::npos,
           "an upper-triangular 0/1 matrix is a total order");
    expect(plain(r).find("symmetric=no; witness (0,1)") != std::string::npos,
           "the first symmetry violation is named");
    expect(hasFn(r, "least = {0}") && hasFn(r, "greatest = {1}") &&
               hasFn(r, "lattice = yes"),
           "the order extremes and lattice test are reported");

    r = run("discrete_relation", {}, {{"matrix", "1,1,0;1,1,0;0,0,1"}});
    expect(r.ok && hasFn(r, "equivalence_classes = {0, 1}, {2}"),
           "a block diagonal relation has the expected classes");

    r = run("discrete_relation", {}, {{"matrix", "1,1,0;0,1,1;0,0,1"}});
    expect(r.ok && plain(r).find("transitive=no; witness (0,2)") !=
                        std::string::npos,
           "the first transitivity violation is named");
    expect(hasFn(r, "transitive_closure = [[1, 1, 1], [0, 1, 1], [0, 0, 1]]"),
           "Warshall adds the missing transitive edge");
    expect(checkPassed(r, "check.discrete_relation_closure_transitive"),
           "the completed closure is transitive");
    r = run("discrete_relation", {}, {{"matrix", "1,0;0"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a ragged relation matrix is refused");
    r = run("discrete_relation", {}, {{"matrix", "1,2;0,1"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a non 0/1 relation matrix is refused");

    // ------------------------------------------------- independence test
    r = run("prob_chisq_indep", {}, {{"table", "10,20;30,40"}});
    expect(r.ok && !r.closedForm && r.functions.size() == 4,
           "chi-square independence reports the statistic, df and tables");
    expectNear(r.numericValue, 0.3729984836, 1e-8,
               "independence p-value for a 2x2 table");
    expect(hasFn(r, "expected: 12 18; 28 42") &&
               hasFn(r,
                     "contributions: 0.33333333 0.22222222; 0.14285714 "
                     "0.095238095"),
           "the expected table and contributions are listed");
    expect(checkPassed(r, "check.chisq_contributions_sum"),
           "the independence contributions add up to the statistic");

    r = run("prob_chisq_indep", {}, {{"table", "5,0;0,5"}});
    expect(r.ok && r.warnings.size() == 1 &&
               r.warnings[0] == "warning.prob_low_expected_count",
           "a small independence table raises the low-count warning");
    r = run("prob_chisq_indep", {}, {{"table", "10,20"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a single-row table is refused");
    r = run("prob_chisq_indep", {}, {{"table", "-1,20;30,40"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "a negative count is refused");

    // ------------------------------------- Phase 5.1: number theory and F_p
    r = run("discrete_recurrence", {}, {{"task", "fibonacci_identities"},
                                        {"m", "10"}, {"n", "15"}});
    expect(r.ok && plain(r) == "gcd(F_10, F_15) = F_5 = 5; F_14*F_16 - F_15^2 = -1",
           "Fibonacci gcd and Cassini identities are exact");
    expect(checkPassed(r, "check.discrete_fibonacci_gcd") &&
               checkPassed(r, "check.discrete_fibonacci_cassini"),
           "the Fibonacci identities are verified independently");

    r = run("discrete_recurrence", {}, {{"task", "pell"}, {"D", "7"}});
    expect(r.ok && plain(r) ==
                        "x^2 - 7 y^2 = 1: (x_1, y_1) = (8, 3), (x_2, y_2) = "
                        "(127, 48), (x_3, y_3) = (2024, 765)",
           "Pell D=7 gives the fundamental solution (8, 3) and its powers");
    expect(checkPassed(r, "check.discrete_pell_norm") &&
               checkPassed(r, "check.discrete_pell_fundamental"),
           "the Pell norm and minimality are verified");
    r = run("discrete_recurrence", {}, {{"task", "pell"}, {"D", "4"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "the Pell equation refuses a perfect square D");

    r = run("discrete_isprime", {{"n", 100}});
    expect(r.ok && checkPassed(r, "check.discrete_isqrt_identity") &&
               checkPassed(r, "check.discrete_isqrt_bounds") &&
               checkPassed(r, "check.discrete_nextprime"),
           "isprime also certifies integer sqrtrem and nextprime");

    r = run("discrete_finite_field", {}, {{"task", "fermat_wilson"},
                                         {"a", "3"}, {"p", "101"}});
    expect(r.ok && plain(r).find("3^(p-1) = 1") != std::string::npos &&
               checkPassed(r, "check.discrete_finite_fermat") &&
               checkPassed(r, "check.discrete_finite_wilson") &&
               checkPassed(r, "check.discrete_finite_fermat_wilson"),
           "Fermat and Wilson theorems hold modulo 101");

    r = run("discrete_finite_field", {}, {{"task", "quadratic_residue"},
                                         {"a", "2"}, {"p", "7"}});
    expect(r.ok && plain(r).find("Legendre(2/7) = 1") != std::string::npos &&
               checkPassed(r, "check.discrete_finite_euler") &&
               checkPassed(r, "check.discrete_finite_square_root"),
           "2 is a quadratic residue modulo 7");
    r = run("discrete_finite_field", {}, {{"task", "quadratic_residue"},
                                         {"a", "3"}, {"p", "7"}});
    expect(r.ok && plain(r).find("Legendre(3/7) = -1") != std::string::npos,
           "3 is a non-residue modulo 7");

    r = run("discrete_finite_field", {}, {{"task", "primitive_root"},
                                         {"p", "11"}});
    expect(r.ok && plain(r) == "primitive root modulo 11: g = 2" &&
               checkPassed(r, "check.discrete_finite_primitive_generator") &&
               checkPassed(r, "check.discrete_finite_primitive_order") &&
               checkPassed(r, "check.discrete_finite_group_sum"),
           "2 generates the multiplicative group modulo 11");

    r = run("discrete_finite_field", {}, {{"task", "poly_factor_fp"},
                                         {"poly", "x^2-1"}, {"p", "7"}});
    expect(r.ok && plain(r) == "x^2 + 6 = (x - 1)(x - 6) (mod 7)" &&
               checkPassed(r, "check.discrete_finite_poly_product") &&
               checkPassed(r, "check.discrete_finite_poly_degree"),
           "x^2 - 1 factors over F_7 as (x-1)(x-6)");
    r = run("discrete_finite_field", {}, {{"task", "poly_factor_fp"},
                                         {"poly", "(x-1)^2*(x-2)"}, {"p", "7"}});
    expect(r.ok && plain(r) ==
                        "x^3 + 3x^2 + 5x + 5 = (x - 1)^2(x - 2) (mod 7)",
           "repeated roots keep their multiplicity over F_7");
    r = run("discrete_finite_field", {}, {{"task", "poly_factor_fp"},
                                         {"poly", "x^2+1"}, {"p", "7"}});
    expect(r.ok && plain(r) == "x^2 + 1 = (x^2 + 1) (mod 7)",
           "x^2 + 1 is irreducible over F_7");

    r = run("discrete_finite_field", {}, {{"task", "fermat_wilson"},
                                         {"a", "2"}, {"p", "9"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "the finite-field route refuses a composite modulus");

    // ---------------------------------------------------------- invalid inputs
    // An explicitly empty list is invalid input, not a request for the topic's
    // demo data.  The UI omits empty fields, so only API callers see this.
    r = run("prob_describe", {}, {{"data", ""}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty data column is refused");
    r = run("prob_bayes", {}, {{"priors", ""}, {"likelihoods", "1/2"}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty prior list is refused");
    r = run("discrete_graph_paths", {}, {{"edges", ""}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty edge list is refused");
    r = run("prob_chisq_indep", {}, {{"table", ""}});
    expect(!r.ok && r.errorCode == "bad_arguments",
           "an empty contingency table is refused");

    r = run("discrete_combinations", {{"n", 3}, {"k", 5}});
    expect(!r.ok && r.errorCode == "bad_arguments", "k > n is refused");

    r = run("prob_binomial", {{"n", 10}, {"k", 11}});
    expect(!r.ok && r.errorCode == "bad_arguments", "k > n is refused (pmf)");

    r = run("prob_normal", {{"x", 1}, {"sigma", 0}});
    expect(!r.ok && r.errorCode == "bad_arguments", "sigma = 0 is refused");

    if (failures == 0) {
        std::cout << "discrete_topics_test: all checks passed\n";
        return 0;
    }
    std::cout << failures << " failure(s)\n";
    return 1;
}
