// Exact discrete mathematics: combinatorics, number theory and recurrences.
// Every expected value is an independent reference number, not a copy of an
// engine intermediate.
#include "infinit/discrete.hpp"
#include "infinit/probability.hpp"

#include "foundation/numeric/numeric.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <map>
#include <string>
#include <vector>

using namespace infinit::discrete;

static int failures = 0;

static void expect(bool condition, const std::string& what) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << what << "\n";
    }
}

static void expectEq(long long actual, long long expected,
                     const std::string& what) {
    expect(actual == expected, what + " (got " + std::to_string(actual) +
                                   ", want " + std::to_string(expected) + ")");
}

static double evalAt(const ode::Ex& expression, const std::string& var,
                     double value) {
    std::map<std::string, double> vars;
    vars[var] = value;
    bool ok = false;
    const double result = ode::evalReal(expression, vars, &ok);
    return ok ? result : std::numeric_limits<double>::quiet_NaN();
}

static void testCombinatorics() {
    long long v = 0;
    expect(safeBinomial(10, 3, &v), "C(10,3) is computed");
    expectEq(v, 120, "C(10,3)");
    expect(safeBinomial(52, 5, &v), "C(52,5) is computed");
    expectEq(v, 2598960, "C(52,5)");
    expect(safeBinomial(60, 30, &v), "C(60,30) fits int64");
    expectEq(v, 118264581564861424LL, "C(60,30)");
    expect(safeBinomial(10, 20, &v), "C(n,k>n) is zero");
    expectEq(v, 0, "C(10,20)");
    expect(!safeBinomial(200, 100, &v), "C(200,100) overflows loudly");
    expect(!safeBinomial(-1, 0, &v), "a negative n is rejected");

    expect(permutationCount(10, 3, &v), "P(10,3) is computed");
    expectEq(v, 720, "P(10,3)");
    expect(permutationCount(5, 6, &v) && v == 0, "P(5,6) is zero, not a refusal");
    expect(!permutationCount(-1, 2, &v), "a negative permutation count is refused");

    expect(multisetPermutationCount({3, 3, 2, 2}, &v),
           "a multiset permutation is computed");
    expectEq(v, 25200, "10!/(3!3!2!2!)");

    expect(multisetCombinationCount(5, 3, &v), "C(n+k-1,k) is computed");
    expectEq(v, 35, "C(7,3)");

    expect(derangementCount(5, &v), "!5 is computed");
    expectEq(v, 44, "!5");
    expect(derangementCount(6, &v), "!6 is computed");
    expectEq(v, 265, "!6");

    expect(stirlingFirstKind(5, 2, &v), "s(5,2) is computed");
    expectEq(v, -50, "s(5,2)");
    expect(stirlingSecondKind(5, 2, &v), "S(5,2) is computed");
    expectEq(v, 15, "S(5,2)");
    expect(stirlingSecondKind(10, 5, &v), "S(10,5) is computed");
    expectEq(v, 42525, "S(10,5)");

    expect(stirlingFirstKind(5, 1, &v), "s(n,1) is computed");
    expectEq(v, 24, "s(5,1) = 4!");
    expect(stirlingFirstKind(4, 1, &v), "s(n,1) keeps its sign");
    expectEq(v, -6, "s(4,1) = -3!");
    expect(stirlingSecondKind(2000000000LL, 1, &v),
           "S(n,1) is one for any n");
    expectEq(v, 1, "S(2e9,1)");
    expect(stirlingFirstKind(2000000000LL, 2000000000LL, &v),
           "s(n,n) is one for any n");
    expectEq(v, 1, "s(n,n)");
    // A table indexed by n must never reach the allocator or wrap n + 1.
    const long long huge = std::numeric_limits<long long>::max();
    expect(!bellNumber(huge, &v), "a huge Bell index is refused");
    expect(!partitionNumber(huge, &v), "a huge partition index is refused");
    expect(!stirlingFirstKind(huge, 2, &v), "a huge Stirling index is refused");
    expect(!stirlingSecondKind(huge, 2, &v), "a huge Stirling index is refused");

    expect(bellNumber(5, &v), "B5 is computed");
    expectEq(v, 52, "B5");
    expect(bellNumber(10, &v), "B10 is computed");
    expectEq(v, 115975, "B10");

    expect(catalanNumber(10, &v), "C10 is computed");
    expectEq(v, 16796, "Catalan(10)");

    expect(partitionNumber(10, &v), "p(10) is computed");
    expectEq(v, 42, "p(10)");
    expect(partitionNumber(100, &v), "p(100) is computed");
    expectEq(v, 190569292, "p(100)");

    expect(partitionsIntoDistinctParts(20, &v) && v == 64,
           "q(20) = 64 distinct-part partitions");
    expect(partitionsIntoOddParts(20, &v) && v == 64,
           "20 has as many odd-part partitions as distinct ones");
    expect(partitionsIntoDistinctParts(0, &v) && v == 1,
           "the empty partition is counted once");
    expect(partitionsWithAtMostKParts(20, 3, &v) && v == 44,
           "p(20, at most 3 parts) = 44");
    expect(partitionsWithAtMostKParts(20, 0, &v) && v == 0,
           "no positive integer has zero parts");
    expect(partitionsWithAtMostKParts(20, 400, &v) && v == 627,
           "a bound above n leaves every partition");

    expect(ballotNumber(5, 3, &v), "the ballot number is computed");
    expectEq(v, 28, "ballot(5,3)");
    expect(ballotNumber(3, 5, &v) && v == 0, "ballot(3,5) is zero");

    expect(inclusionExclusionUnion({24, 8, 2}, &v),
           "inclusion-exclusion is computed");
    expectEq(v, 18, "24 - 8 + 2");
}

static void testNumberTheory() {
    long long g = 0, x = 0, y = 0;
    expect(extendedGcd(240, 46, &g, &x, &y), "extended gcd is computed");
    expectEq(g, 2, "gcd(240,46)");
    expectEq(240 * x + 46 * y, 2, "the Bezout identity holds");

    long long v = 0;
    expect(modPow(2, 10, 1000, &v), "modular exponentiation is computed");
    expectEq(v, 24, "2^10 mod 1000");
    expect(modInverse(3, 11, &v), "the modular inverse exists");
    expectEq(v, 4, "3^-1 mod 11");

    long long product = 0;
    expect(modMultiply(-3, 7, 11, &product), "negative operands are normalised");
    expectEq(product, 1, "-3 * 7 = 1 mod 11");
    expect(modMultiply(900000000000000000LL, 900000000000000000LL,
                       1000000000000000003LL, &product),
           "a product that overflows int64 is reduced");
    expectEq(product, 570000000000000009LL,
             "9e17^2 mod 1e18+3 without overflow");

    Congruence c;
    expect(solveLinearCongruence(4, 2, 6, &c), "a linear congruence is solved");
    expectEq(c.rem, 2, "4x=2 mod 6 has x=2");
    expectEq(c.mod, 3, "the solution class has modulus 3");

    expect(solveGeneralCRT({{2, 3}, {3, 5}}, &c), "CRT with coprime moduli");
    expectEq(c.rem, 8, "x = 8 mod 15");
    expectEq(c.mod, 15, "CRT modulus 15");
    expect(solveGeneralCRT({{1, 4}, {3, 6}}, &c),
           "CRT with non-coprime moduli");
    expectEq(c.rem, 9, "x = 9 mod 12");
    expectEq(c.mod, 12, "CRT modulus 12");
    expect(!solveGeneralCRT({{0, 2}, {1, 4}}, &c),
           "an inconsistent CRT system is refused");

    expect(isPrime(2305843009213693951ULL), "2^61-1 is prime");
    unsigned long long witness = 0;
    expect(!millerRabinWitness(2305843009213693951ULL, &witness),
           "a prime has no Miller-Rabin witness");
    expect(millerRabinWitness(561ULL, &witness) && witness == 3,
           "561 is witnessed composite by base 3");
    expect(millerRabinWitness(2305843009213693953ULL, &witness) &&
               witness != 0,
           "the composite neighbour has a witness base");
    expect(!isPrime(2305843009213693953ULL), "the next number is composite");
    expect(!isPrime(1), "1 is not prime");

    std::map<long long, int> factors;
    expect(factorize(360, &factors), "360 is factorized");
    expect(factors[2] == 3 && factors[3] == 2 && factors[5] == 1,
           "360 = 2^3 * 3^2 * 5");
    {
        std::vector<WeightedEdge> edges = {
            {0, 1, 1}, {1, 2, 1}, {2, 3, 1}, {0, 2, 4}};
        std::vector<WeightedEdge> kruskalTree, primTree;
        long long kruskalTotal = 0, primTotal = 0;
        expect(kruskal(4, edges, &kruskalTree, &kruskalTotal) &&
                   prim(4, edges, &primTree, &primTotal),
               "Kruskal and Prim both find a tree");
        expectEq(kruskalTotal, 3LL, "Kruskal weight 3");
        expectEq(primTotal, 3LL, "Prim weight 3");
        expect(primTree.size() == 3 && primTree[0].from == 0 &&
                   primTree[0].to == 1,
               "Prim starts at 0 and adds the lightest edge first");
        std::vector<WeightedEdge> disconnected = {{0, 1, 1}};
        expect(!prim(3, disconnected, &primTree, &primTotal),
               "Prim refuses a disconnected graph");
    }
    expect(factorize(1000003LL * 1000033LL, &factors),
           "a product of two large primes is factorized");
    expect(factors.size() == 2, "Pollard's Rho finds both factors");

    {
        std::vector<FlowEdge> flow = {
            {0, 1, 1, 0}, {1, 2, 1, 0}, {2, 3, 1, 0}, {0, 2, 4, 0}};
        long long value = 0;
        expect(edmondsKarp(4, &flow, 0, 3, &value), "the flow is solved");
        expectEq(value, 1LL, "max flow is 1");
        MinCut cut;
        expect(minCutFromFlow(4, flow, 0, 3, &cut),
               "the residual network defines a cut");
        expectEq(cut.value, value, "cut capacity equals the max flow");
        expect(cut.sourceSide == std::vector<int>({0, 1, 2}),
               "the source side is {0, 1, 2}");
        expect(cut.cutEdges.size() == 1 && cut.cutEdges[0].from == 2 &&
                   cut.cutEdges[0].to == 3,
               "only 2-3 leaves the source side");
        std::vector<FlowEdge> broken = {{0, 1, 1, 2}};
        expect(!minCutFromFlow(2, broken, 0, 1, &cut),
               "a flow above capacity is refused");
    }

    expect(eulerPhi(36, &v), "phi(36) is computed");
    expectEq(v, 12, "phi(36)");
    expect(carmichaelLambda(36, &v), "lambda(36) is computed");
    expectEq(v, 6, "lambda(36)");

    expect(legendreSymbol(2, 7) == 1, "(2/7) = 1");
    expect(legendreSymbol(3, 7) == -1, "(3/7) = -1");
    expect(legendreSymbol(2, 9) == 0,
           "the Legendre symbol is undefined for a composite modulus");
    expect(legendreSymbol(2, 15) == 0, "15 is not prime");
    expect(jacobiSymbol(2, 15) == 1, "(2/15) = 1");

    expect(primitiveRoot(7, &v), "a primitive root mod 7 exists");
    expectEq(v, 3, "the smallest primitive root mod 7 is 3");

    expect(fibonacciNumber(90, &v), "F90 is computed");
    expectEq(v, 2880067194370816120LL, "F90");
    expect(fibonacciNumber(92, &v), "F92 fits int64");
    expectEq(v, 7540113804746346429LL, "F92");
    expect(!fibonacciNumber(93, &v), "F93 overflows loudly");
    expect(lucasNumber(10, &v), "L10 is computed");
    expectEq(v, 123, "L10");
}

static void testRecurrences() {
    using ode::Rational;
    Rational r(0);

    const std::vector<Rational> fib_c{1, 1};
    const std::vector<Rational> fib_i{0, 1};
    expect(linearRecurrenceNth(fib_c, fib_i, 10, &r), "F10 is computed");
    expect(r == Rational(55), "F10 = 55");
    expect(linearRecurrenceNth(fib_c, fib_i, 90, &r), "F90 is computed");
    expect(r == Rational(2880067194370816120LL), "the recurrence matches F90");

    const std::vector<Rational> repeated_c{3, -3, 1};
    const std::vector<Rational> repeated_i{1, 4, 9};
    expect(linearRecurrenceNth(repeated_c, repeated_i, 10, &r),
           "the repeated-root recurrence is evaluated");
    expect(r == Rational(121), "(n+1)^2 at n=10");

    ClosedForm fib = solveLinearRecurrence(fib_c, fib_i);
    expect(fib.ok, "Fibonacci has a closed form");
    expect(!fib.plain.empty(), "the Fibonacci closed form is printable");
    expect(std::fabs(evalAt(fib.expression, "n", 10) - 55.0) < 1e-6,
           "the Fibonacci closed form gives 55 at n=10");
    expect(std::fabs(evalAt(fib.expression, "n", 20) - 6765.0) < 1e-6,
           "the Fibonacci closed form gives 6765 at n=20");

    ClosedForm repeated = solveLinearRecurrence(repeated_c, repeated_i);
    expect(repeated.ok, "the repeated-root recurrence has a closed form");
    expect(std::fabs(evalAt(repeated.expression, "n", 10) - 121.0) < 1e-6,
           "the repeated-root closed form gives 121 at n=10");

    ClosedForm geometric = solveLinearRecurrence({2}, {1});
    expect(geometric.ok, "a_n = 2 a_{n-1} has a closed form");
    expect(std::fabs(evalAt(geometric.expression, "n", 20) - 1048576.0) < 1e-6,
           "the geometric closed form gives 2^20");

    ClosedForm complex = solveLinearRecurrence({0, -1}, {1, 0});
    expect(complex.ok, "a_n = -a_{n-2} has a complex-root closed form");
    expect(std::fabs(evalAt(complex.expression, "n", 10) - (-1.0)) < 1e-6,
           "cos(5*pi) = -1");

    // A general complex pair, not just the case where the sine coefficient
    // vanishes: a_n = 2a_{n-1} - 2a_{n-2} has roots 1 ± i.
    ClosedForm rotated = solveLinearRecurrence({2, -2}, {1, 0});
    expect(rotated.ok, "a_n = 2a_{n-1} - 2a_{n-2} has a closed form");
    expect(std::fabs(evalAt(rotated.expression, "n", 2) - (-2.0)) < 1e-9,
           "the complex closed form gives -2 at n=2");
    expect(std::fabs(evalAt(rotated.expression, "n", 4) - (-4.0)) < 1e-9,
           "the complex closed form gives -4 at n=4");

    // The rotation angle is acos(-p/2 / r); a two-argument acos silently
    // evaluated to acos(1) = 0 and divided by sin(0).
    ClosedForm spiral = solveLinearRecurrence({-2, -2}, {2, -4});
    expect(spiral.ok, "a_n = -2a_{n-1} - 2a_{n-2} has a closed form");
    expect(std::fabs(evalAt(spiral.expression, "n", 5) - 16.0) < 1e-9,
           "the spiral closed form gives 16 at n=5");

    // A characteristic value outside int64 must be refused, never thrown.
    ClosedForm refused = solveLinearRecurrence(
        {Rational(1LL << 62), Rational(1LL << 62)}, {Rational(1), Rational(1)});
    expect(!refused.ok, "an overflowing characteristic is refused, not thrown");

    // Complex roots of order greater than two: one conjugate pair beside a
    // rational root (a_n = 2^n + cos(n*pi/2)), and two pairs at once.
    ClosedForm cubicComplex = solveLinearRecurrence(
        {Rational(2), Rational(-1), Rational(2)},
        {Rational(2), Rational(2), Rational(3)});
    expect(cubicComplex.ok && cubicComplex.note == "quadratic_factors",
           "a cubic with one complex pair has a closed form");
    expect(std::fabs(evalAt(cubicComplex.expression, "n", 6) - 63.0) < 1e-9,
           "the cubic complex closed form gives 63 at n=6");

    ClosedForm twoPairs =
        solveLinearRecurrence({Rational(5), Rational(-7), Rational(5),
                               Rational(-6)},
                              {Rational(3), Rational(5), Rational(12),
                               Rational(35)});
    expect(twoPairs.ok, "a quartic with two complex pairs has a closed form");
    expect(std::fabs(evalAt(twoPairs.expression, "n", 10) - 60072.0) < 1e-9,
           "the two-pair closed form gives 60072 at n=10");

    // A repeated complex factor needs the n^t multiplier: (x^2 + 1)^2 gives
    // a_n = (C + D n) cos(n*pi/2) + (E + F n) sin(n*pi/2).
    ClosedForm repeatedComplex =
        solveLinearRecurrence({Rational(0), Rational(-2), Rational(0),
                               Rational(-1)},
                              {Rational(1), Rational(1), Rational(-1),
                               Rational(-3)});
    expect(repeatedComplex.ok,
           "a repeated complex factor has a closed form");
    expect(std::fabs(evalAt(repeatedComplex.expression, "n", 7) - (-7.0)) <
               1e-9 &&
               std::fabs(evalAt(repeatedComplex.expression, "n", 9) - 9.0) <
                   1e-9,
           "the repeated complex closed form gives -7 and 9");

    // A real irrational pair is equally supported: (x^2 - 2)(x - 1).
    ClosedForm realSurd =
        solveLinearRecurrence({Rational(1), Rational(2), Rational(-2)},
                              {Rational(3), Rational(1), Rational(5)});
    expect(realSurd.ok && realSurd.note == "quadratic_factors",
           "a real irrational quadratic factor has a closed form");
    expect(std::fabs(evalAt(realSurd.expression, "n", 4) - 9.0) < 1e-9,
           "the surd closed form gives 9 at n=4");

    const long long mod = 1000000007LL;
    std::vector<long long> sequence;
    long long a = 0, b = 1;
    for (int i = 0; i < 24; ++i) {
        sequence.push_back(a);
        const long long next = (a + b) % mod;
        a = b;
        b = next;
    }
    {
        const std::vector<Rational> coeffs = {1};
        const std::vector<Rational> initial = {0};
        const std::vector<Rational> forcing = {1};
        ClosedForm form;
        std::vector<Rational> particular;
        int shift = -1;
        expect(solveForcedLinearRecurrence(coeffs, initial, forcing,
                                           Rational(1), &form, &particular,
                                           &shift),
               "the forced recurrence has a closed form");
        expect(shift == 1 && particular.size() == 1 &&
                   particular[0] == Rational(1),
               "the particular solution is n");
        std::vector<Rational> terms;
        expect(linearRecurrenceTermsForced(coeffs, initial, forcing,
                                           Rational(1), 5, &terms) &&
                   terms[4] == Rational(4),
               "the forced sequence is 0, 1, 2, 3, 4");
        Rational nth;
        expect(linearRecurrenceNthForced(coeffs, initial, forcing,
                                         Rational(1), 4, &nth) &&
                   nth == Rational(4),
               "the ring buffer returns the same term");

        const std::vector<Rational> repeated = {2, -1};
        const std::vector<Rational> repeatedInitial = {0, 1};
        expect(solveForcedLinearRecurrence(repeated, repeatedInitial, forcing,
                                           Rational(1), &form, &particular,
                                           &shift),
               "a repeated root is handled");
        expect(shift == 2 && particular.size() == 1 &&
                   particular[0] == Rational(1, 2),
               "the double root uplifts the ansatz to n^2 / 2");
        expect(linearRecurrenceNthForced(repeated, repeatedInitial, forcing,
                                         Rational(1), 4, &nth) &&
                   nth == Rational(10),
               "n(n+1)/2 at n = 4 is 10");
    }

    const auto found = berlekampMassey(sequence, mod);
    expect(found.size() == 2 && found[0] == 1 && found[1] == 1,
           "Berlekamp–Massey recovers Fibonacci");

    // The modular update used to add two residues in signed arithmetic, which
    // overflows for a prime above LLONG_MAX/2.
    const long long bigMod = 2305843009213693951LL; // 2^61 - 1
    std::vector<long long> bigSequence;
    long long bx = 0, by = 1;
    for (int i = 0; i < 40; ++i) {
        bigSequence.push_back(bx);
        const long long next = (bx + by) % bigMod;
        bx = by;
        by = next;
    }
    const auto bigFound = berlekampMassey(bigSequence, bigMod);
    expect(bigFound.size() == 2 && bigFound[0] == 1 && bigFound[1] == 1,
           "Berlekamp–Massey survives a 61-bit prime modulus");

    std::vector<Rational> exact;
    for (int i = 0; i < 16; ++i) exact.push_back(Rational(sequence[static_cast<std::size_t>(i)]));
    const auto rational_found = berlekampMasseyRational(exact);
    expect(rational_found.size() == 2 && rational_found[0] == Rational(1) &&
               rational_found[1] == Rational(1),
           "exact Berlekamp–Massey recovers Fibonacci");

    std::vector<Rational> p, q;
    expect(recurrenceGeneratingFunction(fib_c, fib_i, &p, &q),
           "the Fibonacci generating function is built");
    expect(q.size() == 3 && q[0] == Rational(1) && q[1] == Rational(-1) &&
               q[2] == Rational(-1),
           "Q(x) = 1 - x - x^2");
    expect(p.size() == 2 && p[0] == Rational(0) && p[1] == Rational(1),
           "P(x) = x");

    // Partial fractions: 1/((1 - x)(1 - 2x)) = 2/(1 - 2x) - 1/(1 - x).
    std::vector<infinit::discrete::PartialFractionTerm> terms;
    expect(infinit::discrete::partialFractionDecomposition(
               {Rational(1)}, {Rational(1), Rational(-3), Rational(2)},
               &terms),
           "the distinct-pole expansion is found");
    expect(terms.size() == 2, "two simple poles give two terms");
    Rational value(0);
    for (const auto& term : terms)
        value = value + term.coefficient;  // 1/(1-r x) has coefficient 1 at n=0
    expect(value == Rational(1), "the partial fractions sum back to P(0)");
    bool sawOne = false, sawTwo = false;
    for (const auto& term : terms) {
        if (term.root == Rational(1)) {
            sawOne = term.coefficient == Rational(-1) && term.power == 1;
        } else if (term.root == Rational(2)) {
            sawTwo = term.coefficient == Rational(2) && term.power == 1;
        }
    }
    expect(sawOne && sawTwo, "the coefficients are -1 and 2");

    // A repeated pole keeps its power: 1/(1 - 2x + x^2) = 1/(1 - x)^2.
    terms.clear();
    expect(infinit::discrete::partialFractionDecomposition(
               {Rational(1)}, {Rational(1), Rational(-2), Rational(1)},
               &terms),
           "the repeated-pole expansion is found");
    expect(terms.size() == 1 && terms[0].root == Rational(1) &&
               terms[0].power == 2 && terms[0].coefficient == Rational(1),
           "1/(1 - x)^2 is a single double pole");

    // An irreducible quadratic has no rational linear factor.
    terms.clear();
    expect(!infinit::discrete::partialFractionDecomposition(
               {Rational(1)}, {Rational(1), Rational(0), Rational(1)},
               &terms),
           "1 + x^2 is refused instead of being split over the reals");

    // Normalising Q(0) != 1 keeps the expansion exact.
    terms.clear();
    expect(infinit::discrete::partialFractionDecomposition(
               {Rational(1)}, {Rational(2), Rational(-2)}, &terms),
           "a scaled denominator is normalised");
    expect(terms.size() == 1 && terms[0].coefficient == Rational(1, 2),
           "the scaling lands in the coefficient");
}

static void testLogic() {
    infinit::discrete::TruthTable table;
    std::string error;
    expect(truthTable("a & b", &table, &error), "a & b has a truth table");
    expect(table.variables.size() == 2, "two variables are recognised");
    expect(table.outputs == std::vector<int>({0, 0, 0, 1}), "AND truth table");
    expect(table.satisfiable && !table.tautology && !table.contradiction,
           "AND is satisfiable but not a tautology");

    expect(truthTable("a | !a", &table, &error), "a | !a has a truth table");
    expect(table.tautology, "a | !a is a tautology");
    expect(table.outputs == std::vector<int>({1, 1}),
           "excluded middle is true on every row");

    expect(truthTable("a & !a", &table, &error), "a & !a has a truth table");
    expect(table.contradiction, "a & !a is a contradiction");

    expect(truthTable("a ^ b", &table, &error), "XOR has a truth table");
    expect(canonicalDnf(table) == "!a & b | a & !b", "XOR canonical DNF");
    expect(minimalSop(table) == "!a & b | a & !b", "XOR minimal SOP");

    expect(truthTable("a & b | a & !b", &table, &error),
           "the redundant formula has a truth table");
    expect(minimalSop(table) == "a", "Quine–McCluskey removes the b literal");

    // Two prime covers with four terms exist for this table; the one with nine
    // literals must win over the ten-literal cover the search meets first.
    infinit::discrete::TruthTable tie;
    tie.variables = {"a", "b", "c", "d"};
    const int tieMask = 3901;
    for (int row = 0; row < 16; ++row) {
        std::vector<int> assignment(4);
        for (int v = 0; v < 4; ++v) assignment[static_cast<std::size_t>(v)] =
            (row >> (3 - v)) & 1;
        tie.assignments.push_back(assignment);
        tie.outputs.push_back((tieMask >> row) & 1);
    }
    const std::string tieSop = minimalSop(tie);
    int tieTerms = 1, tieLiterals = 0;
    for (std::size_t i = 0; i + 2 < tieSop.size(); ++i)
        if (tieSop[i] == ' ' && tieSop[i + 1] == '|' && tieSop[i + 2] == ' ')
            ++tieTerms;
    for (char c : tieSop)
        if (c >= 'a' && c <= 'd') ++tieLiterals;
    expect(tieTerms == 4 && tieLiterals == 9,
           "an equal-term cover with fewer literals wins");

    expect(truthTable("a | b & c", &table, &error), "precedence parses");
    expect(table.variables.size() == 3, "three variables are recognised");
    // a | (b & c): false only for 000.
    expect(table.outputs[0] == 0 && table.outputs[1] == 0 &&
               table.outputs[2] == 0,
           "the rows without a and without b&c are false");
    expect(table.outputs[3] == 1 && table.outputs[4] == 1 &&
               table.outputs[7] == 1,
           "a or b&c makes the formula true");

    expect(truthTable("(a -> b) <-> (!a | b)", &table, &error),
           "implication equivalence parses");
    expect(table.tautology, "(a -> b) <-> (!a | b) is a tautology");

    std::string longFormula;
    for (int i = 0; i < 13; ++i) {
        if (i) longFormula += " & ";
        longFormula += "v" + std::to_string(i);
    }
    expect(!truthTable(longFormula, &table, &error),
           "more than twelve variables is refused");

    expect(truthTable("a ^ b", &table, &error), "XOR has a truth table");
    expect(minimalPos(table) == "(a | b) & (!a | !b)",
           "XOR minimal product of sums");
    expect(truthTable("a & b", &table, &error), "AND has a truth table");
    expect(minimalPos(table) == "(a) & (b)",
           "AND minimal product of sums has one clause per variable");

    expect(truthTable("a ^ b", &table, &error), "XOR has a truth table");
    const std::string kmap = karnaughMap(table);
    expect(kmap == "   b \n   0 1 \n0 | 0 1\n1 | 1 0\n",
           "the Karnaugh map uses Gray-code columns");
    expect(truthTable("a & b & c & d & e", &table, &error),
           "a five-variable formula has a truth table");
    expect(karnaughMap(table).empty(),
           "a map beyond four variables is not attempted");

    bool equivalent = false;
    std::string witness;
    expect(booleanEquivalent("a & b", "b & a", &equivalent, &witness, &error) &&
               equivalent,
           "commutativity is proved by the truth table");
    expect(booleanEquivalent("a | b", "a", &equivalent, &witness, &error) &&
               !equivalent && witness == "a=0, b=1",
           "the first differing row is the counter-example");
    expect(booleanEquivalent("a", "a | b", &equivalent, &witness, &error) &&
               !equivalent && witness == "a=0, b=1",
           "variables missing from one formula still join the table");
    expect(!booleanEquivalent("a &", "a", &equivalent, &witness, &error),
           "an unparsable formula is refused");
}

static void testRelations() {
    using Matrix = std::vector<std::vector<int>>;
    infinit::discrete::RelationAnalysis analysis;

    Matrix equivalence = {{1, 1, 0}, {1, 1, 0}, {0, 0, 1}};
    expect(analyzeRelation(equivalence, &analysis), "equivalence is analysed");
    expect(analysis.equivalence, "the relation is an equivalence");
    expect(analysis.equivalenceClasses.size() == 2,
           "there are two equivalence classes");
    expect(analysis.equivalenceClasses[0] == std::vector<int>({0, 1}),
           "the first class is {0,1}");

    Matrix divisibility = {
        {1, 1, 1, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {0, 0, 0, 1}};
    expect(analyzeRelation(divisibility, &analysis), "a poset is analysed");
    expect(analysis.partialOrder, "divisibility is a partial order");
    expect(!analysis.totalOrder, "divisibility is not a total order");
    expect(analysis.minimal == std::vector<int>({0}), "1 is the least element");
    expect(analysis.greatest == std::vector<int>({3}), "6 is the greatest");
    expect(analysis.hasseEdges.size() == 4, "the Hasse diagram has four covers");
    expect(analysis.lattice, "the divisor lattice is a lattice");

    Matrix chain = {{1, 1, 1}, {0, 1, 1}, {0, 0, 1}};
    expect(analyzeRelation(chain, &analysis), "a chain is analysed");
    expect(analysis.totalOrder && analysis.lattice, "a chain is a total order");

    Matrix closure = {{0, 1, 0}, {0, 0, 1}, {0, 0, 0}};
    expect(analyzeRelation(closure, &analysis), "a closure is analysed");
    expect(analysis.transitiveClosure[0][2] == 1, "Warshall adds 0 -> 2");
    expect(!analysis.transitive, "the original relation is not transitive");

    // Warshall is cubic; an enormous matrix is refused rather than left to
    // run for hours.
    Matrix oversized(600, std::vector<int>(600, 0));
    expect(!analyzeRelation(oversized, &analysis),
           "a 600x600 relation is refused");
}

static void testGraphSizeGuards() {
    const int huge = std::numeric_limits<int>::max();
    std::vector<long long> distance;
    std::vector<int> parent;
    expect(!dijkstra(huge, {}, 0, &distance, &parent),
           "dijkstra refuses an impossible vertex count");
    expect(!bellmanFord(huge, {}, 0, &distance, &parent, nullptr),
           "bellman-Ford refuses an impossible vertex count");
    expect(!isConnectedUndirected(huge, {}),
           "connectivity refuses an impossible vertex count");
    expect(stronglyConnectedComponents(huge, {}).empty(),
           "SCC refuses an impossible vertex count");
    bool flag = false;
    expect(!isBipartite(huge, {}, &flag),
           "bipartiteness refuses an impossible vertex count");
    expect(!hasEulerianCircuit(huge, {}, &flag),
           "Euler refuses an impossible vertex count");
    long long trees = 0;
    expect(!kirchhoffSpanningTrees(huge, {}, &trees),
           "Kirchhoff refuses an impossible vertex count");
}

static void expectDist(const std::vector<long long>& values,
                       const std::vector<long long>& expected,
                       const std::string& what) {
    expect(values == expected, what);
}

static void testGraphs() {
    using infinit::discrete::WeightedEdge;
    using Edge = std::pair<int, int>;
    std::vector<long long> distance;
    std::vector<int> parent;

    std::vector<WeightedEdge> shortest = {
        {0, 1, 1}, {1, 2, 2}, {0, 2, 5}, {2, 3, 1}};
    expect(dijkstra(4, shortest, 0, &distance, &parent), "Dijkstra runs");
    expectDist(distance, {0, 1, 3, 4}, "Dijkstra distances");
    expect(parent[2] == 1, "the shortest path to 2 goes through 1");
    expect(!dijkstra(4, {{0, 1, -1}}, 0, &distance, &parent),
           "a negative edge is refused by Dijkstra");

    std::vector<DijkstraRound> dijkstraTrace;
    expect(dijkstraRounds(4, shortest, 0, &dijkstraTrace, &distance, &parent),
           "the Dijkstra trace runs");
    expect(!dijkstraTrace.empty() && dijkstraTrace.front().settled == 0,
           "the source settles first");
    expect(dijkstraTrace.back().distance == distance,
           "the last recorded row is the answer");
    bool settledFinal = true;
    for (std::size_t i = 0; i < dijkstraTrace.size(); ++i) {
        const auto& row = dijkstraTrace[i];
        if (row.distance[static_cast<std::size_t>(row.settled)] !=
            distance[static_cast<std::size_t>(row.settled)])
            settledFinal = false;
        if (i > 0)
            for (int v = 0; v < 4; ++v)
                if (row.distance[static_cast<std::size_t>(v)] >
                    dijkstraTrace[i - 1].distance[static_cast<std::size_t>(v)])
                    settledFinal = false;
    }
    expect(settledFinal,
           "settled distances match the answer and the rows never rise");
    expect(dijkstraTrace.front().distance[3] ==
               std::numeric_limits<long long>::max(),
           "the first row still carries a tentative infinity");
    expect(dijkstraTrace.size() == 4,
           "every reachable vertex settles once");
    expect(!dijkstraRounds(4, {{0, 1, -1}}, 0, &dijkstraTrace, &distance,
                           &parent),
           "the trace refuses a negative edge");

    bool negative = false;
    std::vector<WeightedEdge> negative_edges = {{0, 1, 2}, {1, 2, -1}};
    expect(bellmanFord(4, negative_edges, 0, &distance, &parent, &negative),
           "Bellman–Ford runs");
    expect(!negative, "there is no negative cycle");
    expectDist(distance, {0, 2, 1, std::numeric_limits<long long>::max()},
               "Bellman–Ford distances");
    std::vector<WeightedEdge> cycle = {{0, 1, 1}, {1, 0, -2}};
    expect(bellmanFord(2, cycle, 0, &distance, &parent, &negative),
           "Bellman–Ford detects a reachable cycle");
    expect(negative, "the negative cycle is reported");

    std::vector<WeightedEdge> square = {
        {0, 1, 1}, {1, 2, 2}, {2, 3, 3}, {0, 3, 4}};
    std::vector<WeightedEdge> tree;
    long long total = 0;
    expect(kruskal(4, square, &tree, &total), "Kruskal builds a spanning tree");
    expectEq(total, 6, "the minimum spanning weight");
    expect(tree.size() == 3, "the tree has n-1 edges");
    expect(!kruskal(0, {}, &tree, &total),
           "an empty graph is refused like every other graph routine");

    std::vector<KruskalRound> kruskalTrace;
    expect(kruskalRounds(3, {{0, 1, 2}, {0, 1, 1}, {1, 2, 3}, {0, 2, 4}},
                         &kruskalTrace, &tree, &total),
           "the Kruskal trace runs");
    expect(kruskalTrace.size() == 3 && kruskalTrace[0].edge.weight == 1 &&
               kruskalTrace[0].accepted,
           "the lightest parallel edge is tried first");
    expect(!kruskalTrace[1].accepted && kruskalTrace[1].total == 1,
           "a parallel edge is skipped without changing the total");
    expect(kruskalTrace[2].accepted && kruskalTrace[2].edge.from == 1 &&
               kruskalTrace[2].edge.to == 2 && kruskalTrace[2].total == 4,
           "the trace stops once n - 1 edges are accepted");
    expect(!kruskalRounds(3, {{0, 9, 1}}, &kruskalTrace, &tree, &total),
           "the trace refuses an out-of-range edge");

    std::vector<Edge> directed = {{0, 1}, {0, 2}, {1, 3}, {2, 3}};
    TraversalTrace bfs;
    expect(breadthFirstTrace(4, directed, 0, &bfs), "BFS runs");
    expect(bfs.order == std::vector<int>({0, 1, 2, 3}), "BFS discovery order");
    expect(bfs.frontier.size() == 4 &&
               bfs.frontier[0] == std::vector<int>({1, 2}),
           "BFS records the queue after each discovery");
    expect(bfs.parent[3] == 1, "BFS parents form the discovery tree");
    TraversalTrace dfs;
    expect(depthFirstTrace(4, directed, 0, &dfs), "DFS runs");
    expect(dfs.order == std::vector<int>({0, 1, 3, 2}),
           "DFS preorder visits the deep branch first");
    expect(dfs.frontier.size() == 4 &&
               dfs.frontier[3] == std::vector<int>({0, 2}),
           "DFS records the active recursion path");
    expect(!breadthFirstTrace(4, {{0, 9}}, 0, &bfs),
           "BFS refuses an out-of-range edge");
    expect(!depthFirstTrace(4, directed, 4, &dfs),
           "DFS refuses an out-of-range source");

    DepthFirstOrder order;
    expect(depthFirstOrder(4, directed, 0, &order), "DFS order runs");
    expect(order.acyclic && order.topological.size() == 4,
           "a DAG has a topological order");
    expect(order.topological.front() == 0 && order.topological.back() == 3,
           "the source comes first and the sink last");
    expect(order.discovery[0] == 1,
           "the first root is discovered at time one");
    expect(order.parent[3] == 1 && order.parent[2] == 0,
           "the parent tree follows the first discovery");
    bool crossed = false;
    for (const auto& edge : order.classes)
        if (edge.from == 2 && edge.to == 3)
            crossed = edge.kind == 3;  // 3 was finished from the 1 branch
    expect(crossed, "2->3 is a cross edge");

    // 0->1->2 already reaches 2 before the direct edge is examined, so 0->2 is
    // a forward edge; the back edge in the cycle closes a loop.
    DepthFirstOrder forwardOrder;
    expect(depthFirstOrder(3, {{0, 1}, {0, 2}, {1, 2}}, 0, &forwardOrder),
           "forward-edge graph runs");
    bool sawForward = false;
    for (const auto& edge : forwardOrder.classes)
        if (edge.from == 0 && edge.to == 2) sawForward = edge.kind == 2;
    expect(sawForward, "0->2 is a forward edge");

    DepthFirstOrder cyclicOrder;
    expect(depthFirstOrder(3, {{0, 1}, {1, 2}, {2, 0}}, 0, &cyclicOrder),
           "the directed cycle runs");
    expect(!cyclicOrder.acyclic && cyclicOrder.topological.empty(),
           "a directed cycle has no topological order");
    bool sawBack = false;
    for (const auto& edge : cyclicOrder.classes)
        if (edge.kind == 1) sawBack = true;
    expect(sawBack, "the cycle closes on a back edge");

    DepthFirstOrder loopOrder;
    expect(depthFirstOrder(1, {{0, 0}}, 0, &loopOrder), "a self-loop runs");
    expect(!loopOrder.acyclic && loopOrder.classes.size() == 1 &&
               loopOrder.classes[0].kind == 1,
           "a self-loop is a back edge");

    DepthFirstOrder forestOrder;
    expect(depthFirstOrder(3, {{0, 1}}, 1, &forestOrder),
           "a forest starting outside the first component runs");
    expect(forestOrder.discovery[1] == 1 && forestOrder.parent[0] == -1,
           "the requested root is visited first");
    expect(forestOrder.topological.size() == 3,
           "an acyclic forest still orders every vertex");
    expect(!depthFirstOrder(3, {{0, 9}}, 0, &forestOrder),
           "DFS order refuses an out-of-range edge");
    expect(!depthFirstOrder(3, {}, 3, &forestOrder),
           "DFS order refuses an out-of-range root");

    std::vector<BellmanFordRound> rounds;
    std::vector<WeightedEdge> chain = {{1, 2, 1}, {0, 1, 1}};
    const long long unreachable = std::numeric_limits<long long>::max();
    expect(bellmanFordRounds(3, chain, 0, &rounds, &distance, &parent,
                             &negative),
           "round-trace Bellman–Ford runs");
    expect(rounds.size() == 2, "two relaxation passes run");
    expect(rounds[0].distance ==
               std::vector<long long>({0, 1, unreachable}) &&
               rounds[0].changed,
           "the first pass relaxes 0 -> 1");
    expect(rounds[1].distance == std::vector<long long>({0, 1, 2}) &&
               rounds[1].changed,
           "the second pass relaxes 1 -> 2");

    std::vector<std::vector<long long>> matrix;
    std::vector<WeightedEdge> pairs = {
        {0, 1, 1}, {1, 2, 2}, {0, 2, 5}, {2, 3, 1}};
    expect(floydWarshall(4, pairs, &matrix, &negative),
           "Floyd–Warshall runs");
    expect(matrix[0] == std::vector<long long>({0, 1, 3, 4}),
           "row 0 of the distance matrix");
    expect(matrix[1] == std::vector<long long>({unreachable, 0, 2, 3}),
           "row 1 of the distance matrix");
    expect(!negative, "the matrix has no negative cycle");
    std::vector<WeightedEdge> negative_cycle_edges = {{0, 1, 1}, {1, 0, -2}};
    expect(floydWarshall(2, negative_cycle_edges, &matrix, &negative),
           "Floyd–Warshall runs on a negative cycle");
    expect(negative, "the negative diagonal entry is detected");
    expect(!floydWarshall(0, {}, &matrix, &negative),
           "Floyd–Warshall refuses an empty graph");

    std::vector<infinit::discrete::FlowEdge> flow_edges = {
        {0, 1, 3, 0}, {0, 2, 2, 0}, {1, 2, 1, 0},
        {1, 3, 2, 0}, {2, 3, 3, 0}};
    long long flow = 0;
    expect(edmondsKarp(4, &flow_edges, 0, 3, &flow), "Edmonds–Karp runs");
    expectEq(flow, 5, "the maximum flow is 5");

    // Parallel edges: the sink caps the flow at four, so the two 0->1 edges
    // must split four units between them rather than each subtract the shared
    // residual.
    std::vector<infinit::discrete::FlowEdge> parallel = {
        {0, 1, 3, 0}, {0, 1, 2, 0}, {1, 2, 4, 0}};
    long long parallelFlow = 0;
    expect(edmondsKarp(3, &parallel, 0, 2, &parallelFlow),
           "Edmonds–Karp handles parallel edges");
    expectEq(parallelFlow, 4, "the parallel-edge flow is 4");
    expect(parallel[0].flow + parallel[1].flow == 4 &&
               parallel[2].flow == 4,
           "the per-edge flows sum to the total");
    expect(parallel[0].flow <= parallel[0].capacity &&
               parallel[1].flow <= parallel[1].capacity,
           "no edge carries more than its capacity");

    auto components = stronglyConnectedComponents(
        4, {{0, 1}, {1, 2}, {2, 0}, {2, 3}});
    expect(components.size() == 2, "there are two strongly connected components");
    expect(components[0] == std::vector<int>({0, 1, 2}),
           "the cycle is one component");

    auto bridges = infinit::discrete::bridges(4, {{0, 1}, {1, 2}, {2, 3}});
    expect(bridges.size() == 3, "a path has three bridges");
    auto cyclic = infinit::discrete::bridges(3, {{0, 1}, {1, 2}, {2, 0}});
    expect(cyclic.empty(), "a triangle has no bridge");

    expect(isConnectedUndirected(4, {{0, 1}, {1, 2}, {2, 3}}),
           "a path is connected");
    expect(!isConnectedUndirected(3, {{0, 1}}), "an isolated vertex disconnects");

    std::vector<std::vector<long long>> k4(4, std::vector<long long>(4, 0));
    std::vector<std::vector<long long>> c4(4, std::vector<long long>(4, 0));
    for (int i = 0; i < 4; ++i)
        for (int j = i + 1; j < 4; ++j) {
            k4[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] = 1;
            k4[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = 1;
        }
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4;
        c4[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] = 1;
        c4[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = 1;
    }
    long long trees = 0;
    expect(kirchhoffSpanningTrees(4, k4, &trees), "K4 is counted");
    expectEq(trees, 16, "K4 has 16 spanning trees");
    expect(kirchhoffSpanningTrees(4, c4, &trees), "C4 is counted");
    expectEq(trees, 4, "C4 has 4 spanning trees");
    expect(!kirchhoffSpanningTrees(3, {{0, 1, 0}, {1, 0, 1}, {0}}, &trees),
           "a short final row is refused");
    expect(!kirchhoffSpanningTrees(
               3, {{0, 1, 0}, {0, 0, 1}, {0, 1, 0}}, &trees),
           "an asymmetric matrix is refused");
    expect(!kirchhoffSpanningTrees(
               3, {{0, 1, 0}, {1, 0, 1}, {0, 1, -5}}, &trees),
           "a negative weight in the final row is refused");

    bool flag = false;
    expect(hasEulerianCircuit(3, {{0, 1}, {1, 2}, {2, 0}}, &flag),
           "Eulerian check runs");
    expect(flag, "a triangle is Eulerian");
    expect(hasEulerianCircuit(3, {{0, 1}, {1, 2}}, &flag), "path check runs");
    expect(!flag, "a path is not Eulerian");
    expect(hasEulerianCircuit(4, {{0, 1}, {1, 2}, {2, 0}}, &flag),
           "an Eulerian triangle with an isolated vertex");
    expect(flag, "isolated vertices do not break an Eulerian circuit");

    expect(isBipartite(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}}, &flag),
           "bipartite check runs");
    expect(flag, "C4 is bipartite");
    expect(isBipartite(3, {{0, 1}, {1, 2}, {2, 0}}, &flag),
           "triangle check runs");
    expect(!flag, "a triangle is not bipartite");

    expectEq(chromaticNumberSmall(3, {{0, 1}, {1, 2}, {2, 0}}), 3,
             "the chromatic number of K3");
    expectEq(chromaticNumberSmall(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}}), 2,
             "the chromatic number of C4");
    expectEq(chromaticNumberSmall(
                 6, {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 2},
                     {2, 3}, {3, 4}, {4, 5}, {5, 1}}),
             4, "an odd wheel needs four colours");
    expectEq(chromaticNumberSmall(0, {}), 0, "the empty graph needs no colour");

    expect(hasHamiltonianCycle(4, {{0, 1}, {1, 2}, {2, 3}, {3, 0}}, &flag),
           "Hamiltonian check runs");
    expect(flag, "C4 has a Hamiltonian cycle");
    expect(hasHamiltonianCycle(4, {{0, 1}, {0, 2}, {0, 3}}, &flag),
           "star check runs");
    expect(!flag, "a star has no Hamiltonian cycle");
    expect(hasHamiltonianCycle(2, {{0, 1}}, &flag), "K2 is checked");
    expect(!flag, "K2 has no simple Hamiltonian cycle");
    expect(hasHamiltonianCycle(3, {{0, 1}, {1, 2}, {2, 0}}, &flag),
           "K3 is checked");
    expect(flag, "K3 has a Hamiltonian cycle");
    expect(!hasHamiltonianCycle(21, {}, &flag),
           "Hamiltonian search refuses more than twenty vertices");
}

static int indexOfLabel(const GroupTable& table, const std::string& label) {
    for (std::size_t i = 0; i < table.labels.size(); ++i)
        if (table.labels[i] == label) return static_cast<int>(i);
    return -1;
}

static void testGroups() {
    // ------------------------------------------------------- permutations
    Permutation permutation;
    expect(parsePermutationCycles("(1 2 3)", 3, &permutation),
           "a 3-cycle parses");
    expect(permutation.image == std::vector<int>({1, 2, 0}),
           "the 3-cycle image is 1 -> 2 -> 3 -> 1");
    expect(permutationCycleNotation(permutation) == "(1 2 3)",
           "the cycle notation round-trips");
    expectEq(permutationOrder(permutation), 3, "a 3-cycle has order 3");
    expectEq(permutationParity(permutation), 1, "a 3-cycle is even");

    Permutation two;
    expect(parsePermutationCycles("(1 2)", 3, &two), "a transposition parses");
    expectEq(permutationOrder(two), 2, "a transposition has order 2");
    expectEq(permutationParity(two), -1, "a transposition is odd");

    Permutation doubleTransposition;
    expect(parsePermutationCycles("(1 2)(3 4)", 4, &doubleTransposition),
           "a product of disjoint transpositions parses");
    expectEq(permutationOrder(doubleTransposition), 2,
             "two disjoint transpositions have order 2");
    expectEq(permutationParity(doubleTransposition), 1,
             "two transpositions are even");

    Permutation identity;
    expect(parsePermutationCycles("()", 4, &identity), "the identity parses");
    expect(permutationCycleNotation(identity) == "()",
           "the identity prints as ()");
    expectEq(permutationOrder(identity), 1, "the identity has order 1");

    Permutation bare;
    expect(parsePermutationCycles("2 3 1", 3, &bare),
           "a bare cycle parses");
    expect(permutationsEqual(bare, permutation),
           "a bare cycle matches its parenthesised form");

    // (1 2) * (2 3) = (1 2 3) with right-to-left composition.
    const Permutation composed = composePermutations(two, [&] {
        Permutation other;
        parsePermutationCycles("(2 3)", 3, &other);
        return other;
    }());
    expect(permutationCycleNotation(composed) == "(1 2 3)",
           "the composition is (1 2 3)");
    expect(permutationCycleNotation(composePermutations(two, two)) == "()",
           "a transposition squared is the identity");
    expect(permutationCycleNotation(inversePermutation(permutation)) ==
               "(1 3 2)",
           "the inverse of (1 2 3) is (1 3 2)");
    expect(permutationCycleNotation(
               composePermutations(permutation,
                                   inversePermutation(permutation))) == "()",
           "a permutation times its inverse is the identity");

    // Non-disjoint cycles are composed right to left as written.
    Permutation product;
    expect(parsePermutationCycles("(1 2)(2 3)", 3, &product),
           "non-disjoint cycles parse as a product");
    expect(permutationCycleNotation(product) == "(1 2 3)",
           "the written product matches (1 2 3)");

    Permutation rejected;
    expect(!parsePermutationCycles("(1 4)", 3, &rejected),
           "a point outside the degree is refused");
    expect(!parsePermutationCycles("(1 1)", 3, &rejected),
           "a repeated point is refused");
    expect(!parsePermutationCycles("(1 2", 3, &rejected),
           "an unbalanced cycle is refused");
    expect(!parsePermutationCycles("(1 2)", 13, &rejected),
           "a degree above twelve is refused");

    // ------------------------------------------------------- Cayley tables
    GroupTable table;
    expect(buildGroupTable("zn", 4, &table), "Z_4 builds");
    expect(table.labels.size() == 4 && table.labels[0] == "0" &&
               table.labels[3] == "3",
           "Z_4 has the labels 0..3");
    expect(table.identity == 0 && table.product[3][2] == 1,
           "3 + 2 = 1 in Z_4");
    expect(table.abelian, "Z_4 is abelian");
    int order = 0;
    expect(elementOrder(table, 3, &order) && order == 4,
           "3 has order 4 in Z_4");
    expect(elementOrder(table, 2, &order) && order == 2,
           "2 has order 2 in Z_4");

    expect(buildGroupTable("znstar", 8, &table), "Z_8^* builds");
    expect(table.labels.size() == 4 && table.labels[0] == "1" &&
               table.labels[3] == "7",
           "the units of Z_8 are 1, 3, 5, 7");
    expect(table.abelian && table.identity == 0,
           "Z_8^* is abelian with identity 1");
    bool allTwo = true;
    for (int element = 1; element < 4; ++element)
        if (!elementOrder(table, element, &order) || order != 2)
            allTwo = false;
    expect(allTwo, "every non-identity unit of Z_8 has order 2");

    expect(buildGroupTable("sn", 3, &table), "S_3 builds");
    expect(table.labels.size() == 6 && table.labels[0] == "()",
           "S_3 has six elements and the identity first");
    expect(!table.abelian, "S_3 is non-abelian");
    const int transpositionIndex = indexOfLabel(table, "(1 2)");
    const int cycleIndex = indexOfLabel(table, "(1 2 3)");
    expect(transpositionIndex > 0 && cycleIndex > 0,
           "the cycle labels are found");
    expect(elementOrder(table, transpositionIndex, &order) && order == 2,
           "(1 2) has order 2");
    expect(elementOrder(table, cycleIndex, &order) && order == 3,
           "(1 2 3) has order 3");

    expect(buildGroupTable("dn", 4, &table), "D_4 builds");
    expect(table.labels.size() == 8 && table.labels[0] == "e" &&
               table.labels[1] == "r",
           "D_4 has the rotation and reflection labels");
    expect(!table.abelian, "D_4 is non-abelian");
    expect(elementOrder(table, 1, &order) && order == 4, "r has order 4");
    expect(elementOrder(table, 4, &order) && order == 2, "s has order 2");
    expect(table.product[4][1] == 5,
           "s * r = s r in D_4");
    expect(table.product[1][4] == 7,
           "r * s = s r^3 in D_4");

    expect(!buildGroupTable("sn", 5, &table),
           "S_5 is refused by the table cap");
    expect(!buildGroupTable("znstar", 61, &table),
           "a unit group above sixteen elements is refused");
    expect(!buildGroupTable("dn", 7, &table),
           "D_7 is refused by the table cap");
    expect(!buildGroupTable("zn", 13, &table),
           "Z_13 is refused by the table cap");
    expect(!buildGroupTable("cyclic", 4, &table), "an unknown family is refused");

    // Subgroups and cosets.
    std::vector<int> subgroup;
    expect(generatedSubgroup(table, {1}, &subgroup),
           "the subgroup generated by r runs");
    expect(subgroup == std::vector<int>({0, 1, 2, 3}),
           "r generates the rotation subgroup of D_4");
    expect(generatedSubgroup(table, {1, 4}, &subgroup) &&
               subgroup.size() == 8,
           "r and s generate all of D_4");
    expect(!generatedSubgroup(table, {9}, &subgroup),
           "an out-of-range generator is refused");
    expect(!generatedSubgroup(table, {}, &subgroup),
           "an empty generator list is refused");

    expect(buildGroupTable("zn", 8, &table), "Z_8 builds");
    expect(generatedSubgroup(table, {2}, &subgroup) &&
               subgroup == std::vector<int>({0, 2, 4, 6}),
           "2 generates {0, 2, 4, 6} in Z_8");

    // ------------------------------------------------- axiom verification
    GroupAxiomWitness failure;
    expect(verifyGroupTable({{0, 1}, {1, 0}}, &table, &failure),
           "the two-element table is a group");
    expect(table.identity == 0 && table.abelian,
           "Z_2 has identity 0 and is abelian");
    expect(verifyGroupTable({{0}}, &table, &failure),
           "the one-element table is a group");
    expect(verifyGroupTable({{0, 1, 2}, {1, 2, 0}, {2, 0, 1}}, &table,
                            &failure),
           "the cyclic table of order three is a group");

    expect(!verifyGroupTable({{0, 1}, {0, 0}}, &table, &failure) &&
               failure.axiom == "associativity",
           "a non-associative table reports associativity");
    expect(failure.witness.find("*") != std::string::npos,
           "the associativity witness names the triple");
    expect(!verifyGroupTable({{0, 0}, {0, 1}}, &table, &failure) &&
               failure.axiom == "inverse",
           "a table with a missing inverse reports it");
    expect(!verifyGroupTable({{0, 0}, {0, 0}}, &table, &failure) &&
               failure.axiom == "identity",
           "a table without an identity reports it");
    expect(!verifyGroupTable({{0, 1}, {1, 2}}, &table, &failure) &&
               failure.axiom == "closure",
           "an entry outside the labels reports closure");
    expect(!verifyGroupTable({{0, 1}, {1}}, &table, &failure) &&
               failure.axiom.empty(),
           "a non-square table is refused");
    expect(!verifyGroupTable(std::vector<std::vector<int>>(9,
                                std::vector<int>(9, 0)),
                             &table, &failure),
           "a table above eight elements is refused");
}

static void testJointPmf() {
    using ode::Rational;
    using infinit::probability::JointPmfTable;
    using infinit::probability::JointPmfAnalysis;

    // P(0,0) = 1/2, P(0,1) = 1/4, P(1,0) = 0, P(1,1) = 1/4.
    JointPmfTable table;
    table.xValues = {Rational(0), Rational(1)};
    table.yValues = {Rational(0), Rational(1)};
    table.probabilities = {{Rational(1, 2), Rational(1, 4)},
                           {Rational(0), Rational(1, 4)}};
    JointPmfAnalysis analysis;
    expect(infinit::probability::analyzeJointPmf(table, &analysis),
           "the default joint table is valid");
    expect(analysis.xMarginal ==
               std::vector<Rational>({Rational(3, 4), Rational(1, 4)}),
           "the X marginal is 3/4, 1/4");
    expect(analysis.yMarginal ==
               std::vector<Rational>({Rational(1, 2), Rational(1, 2)}),
           "the Y marginal is 1/2, 1/2");
    expect(analysis.expectedX.n == 1 && analysis.expectedX.d == 4,
           "E[X] is 1/4");
    expect(analysis.expectedY.n == 1 && analysis.expectedY.d == 2,
           "E[Y] is 1/2");
    expect(analysis.varianceX.n == 3 && analysis.varianceX.d == 16,
           "Var(X) is 3/16");
    expect(analysis.varianceY.n == 1 && analysis.varianceY.d == 4,
           "Var(Y) is 1/4");
    expect(analysis.covariance.n == 1 && analysis.covariance.d == 8,
           "Cov(X,Y) is 1/8");
    expect(!analysis.independent, "the table is dependent");
    expect(analysis.witnessX == 0 && analysis.witnessY == 0,
           "the first failing cell is (0, 0)");
    expect(analysis.witnessJoint.n == 1 && analysis.witnessJoint.d == 2 &&
               analysis.witnessProduct.n == 3 &&
               analysis.witnessProduct.d == 8,
           "the witness reports 1/2 against 3/8");
    double correlation = 0.0;
    expect(infinit::probability::jointCorrelation(analysis, &correlation),
           "the correlation exists");
    expect(std::fabs(correlation - 0.5773502691896258) < 1e-12,
           "the correlation is 1/sqrt(3)");

    // Independent uniform table.
    table.probabilities = {{Rational(1, 4), Rational(1, 4)},
                           {Rational(1, 4), Rational(1, 4)}};
    expect(infinit::probability::analyzeJointPmf(table, &analysis),
           "the uniform table is valid");
    expect(analysis.independent, "the uniform table is independent");
    expect(analysis.covariance.isZero(), "independence forces zero covariance");
    expect(analysis.witnessX == -1 && analysis.witnessY == -1,
           "an independent table has no witness");

    // Degenerate table: one variance is zero, so no correlation.
    table.probabilities = {{Rational(1), Rational(0)},
                           {Rational(0), Rational(0)}};
    expect(infinit::probability::analyzeJointPmf(table, &analysis),
           "the degenerate table is valid");
    expect(analysis.independent, "a one-point distribution is independent");
    expect(!infinit::probability::jointCorrelation(analysis, &correlation),
           "the correlation is refused when a variance is zero");

    // Non-unit total, negative entry, duplicate label, ragged rows, caps.
    table.probabilities = {{Rational(1, 2), Rational(1, 2)},
                           {Rational(1, 2), Rational(1, 2)}};
    expect(!infinit::probability::analyzeJointPmf(table, &analysis),
           "a table whose mass is two is refused");
    table.probabilities = {{Rational(3, 2), Rational(-1, 2)}};
    table.xValues = {Rational(0)};
    table.yValues = {Rational(0), Rational(1)};
    expect(!infinit::probability::analyzeJointPmf(table, &analysis),
           "a negative probability is refused");
    table.probabilities = {{Rational(1, 2), Rational(1, 2)},
                           {Rational(0), Rational(0)}};
    table.xValues = {Rational(0), Rational(0)};
    table.yValues = {Rational(0), Rational(1)};
    expect(!infinit::probability::analyzeJointPmf(table, &analysis),
           "a duplicate X label is refused");
    table.xValues = {Rational(0), Rational(1)};
    table.probabilities = {{Rational(1, 2)},
                           {Rational(1, 4), Rational(1, 4)}};
    expect(!infinit::probability::analyzeJointPmf(table, &analysis),
           "a ragged table is refused");
    table.probabilities.assign(13, std::vector<Rational>(1, Rational(0)));
    table.xValues.assign(13, Rational(0));
    table.yValues = {Rational(0)};
    expect(!infinit::probability::analyzeJointPmf(table, &analysis),
           "a table above twelve rows is refused");
}

int main() {
    testCombinatorics();
    testNumberTheory();
    testRecurrences();
    testLogic();
    testRelations();
    testGraphSizeGuards();
    testGraphs();
    testGroups();
    testJointPmf();
    if (failures == 0) {
        std::cout << "discrete_test: all checks passed\n";
        return 0;
    }
    std::cout << "discrete_test: " << failures << " failure(s)\n";
    return 1;
}
