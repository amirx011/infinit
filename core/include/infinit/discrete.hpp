// infinit — exact discrete mathematics.
// SPDX-License-Identifier: Apache-2.0
//
// Combinatorics, number theory and constant-coefficient recurrences.  Every
// integer routine is overflow checked: a result that does not fit in int64 is
// refused instead of wrapping.  Nothing here allocates global state, so the
// routines are safe to call from concurrent Flutter isolates.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "foundation/expression/expr.hpp"

namespace infinit {
namespace discrete {

// ---------------------------------------------------------------- combinatorics

// C(n, k).  Returns false when an intermediate or the result would not fit in
// int64.  Out-of-range arguments are clamped the mathematical way: k > n gives
// 0, a negative argument is an error.
bool safeBinomial(long long n, long long k, long long* out);

// P(n, r) = n! / (n - r)!.
bool permutationCount(long long n, long long r, long long* out);

// n! / (c1! c2! ...), the number of distinct arrangements of a multiset.
bool multisetPermutationCount(const std::vector<long long>& counts, long long* out);

// C(n + k - 1, k), combinations with unrestricted repetition.
bool multisetCombinationCount(long long n, long long k, long long* out);

// Number of ways to choose k of n distinct items, no repetition.
inline bool combinationCount(long long n, long long k, long long* out) {
    return safeBinomial(n, k, out);
}

// Derangement count !n.
bool derangementCount(long long n, long long* out);

// Signed Stirling numbers of the first kind, s(n, k).
bool stirlingFirstKind(long long n, long long k, long long* out);

// Stirling numbers of the second kind, S(n, k).
bool stirlingSecondKind(long long n, long long k, long long* out);

// Bell number B_n.
bool bellNumber(long long n, long long* out);

// Catalan number C_n = binom(2n, n) / (n + 1).
bool catalanNumber(long long n, long long* out);

// Integer partition number p(n), Euler's pentagonal recurrence.
bool partitionNumber(long long n, long long* out);

// Partitions of n into distinct parts, Euler's q(n).
bool partitionsIntoDistinctParts(long long n, long long* out);

// Partitions of n into odd parts (equal to q(n) by Euler's theorem).
bool partitionsIntoOddParts(long long n, long long* out);

// Partitions of n into at most k parts.  By conjugation this equals the
// partitions whose largest part is at most k.
bool partitionsWithAtMostKParts(long long n, long long k, long long* out);

// Exact ballot / Bertrand number: (a - b + 1)/(a + 1) * binom(a + b, b).
bool ballotNumber(long long a, long long b, long long* out);

// Inclusion–exclusion over a family of sets.  `intersection_sizes[i]` is the
// sum of the sizes of all intersections of i+1 sets; the result is
// |union| = sum_{k>=1} (-1)^(k+1) S_k.
bool inclusionExclusionUnion(const std::vector<long long>& intersection_sizes,
                             long long* out);

// ---------------------------------------------------------------- number theory

struct Congruence {
    long long rem{0};
    long long mod{1};
};

// Greates common divisor and Bezout coefficients: a*x + b*y = g.
// Returns false when a coefficient would overflow int64.
bool extendedGcd(long long a, long long b, long long* g, long long* x,
                 long long* y);

// gcd-only wrapper that never overflows.
long long gcd64(long long a, long long b);

// base^exponent mod modulus.  modulus must be positive.
bool modPow(long long base, unsigned long long exponent, long long modulus,
            long long* out);

// (a * b) mod m without intermediate overflow.  Negative operands are
// normalised into [0, m); m must be positive.
bool modMultiply(long long a, long long b, long long m, long long* out);

// Modular inverse of a modulo m, normalized to [0, m).  False when gcd != 1.
bool modInverse(long long a, long long m, long long* out);

// Solve a*x = b (mod m).  On success writes the smallest non-negative
// representative and the modulus of the solution class.
bool solveLinearCongruence(long long a, long long b, long long m,
                           Congruence* out);

// General CRT for non-coprime moduli.  False when the system is inconsistent
// or an intermediate would overflow.
bool solveGeneralCRT(const std::vector<Congruence>& equations, Congruence* out);

// Deterministic Miller–Rabin for the full unsigned 64-bit range.
bool isPrime(unsigned long long n);

// Integer square root with remainder: n = root^2 + rem and 0 <= rem <= 2*root.
bool isqrtRem(uint64_t n, uint64_t* root, uint64_t* rem);

// Smallest prime strictly greater than n, or 0 when the 64-bit range ends
// before another prime exists.
uint64_t nextPrime(uint64_t n);

// Fermat's little theorem a^(p-1) = 1 (mod p) and Wilson's theorem
// (p-1)! = -1 (mod p), for an odd prime p and gcd(a, p) = 1.
bool fermatWilsonCheck(long long a, long long p);

// The first deterministic Miller-Rabin base (from the seven-base set) that
// proves n composite, or false when n is prime.  n must be within 64 bits.
bool millerRabinWitness(unsigned long long n, unsigned long long* witness);

// Prime factorization with Pollard's Rho and Brent cycle detection.
// `out` maps prime -> exponent.  False only for n == 0 or arithmetic refusal.
bool factorize(long long n, std::map<long long, int>* out);

bool eulerPhi(long long n, long long* out);
bool carmichaelLambda(long long n, long long* out);

// Legendre symbol (a/p), p an odd prime.  Returns -1, 0 or 1, and 0 when p
// is not an odd prime (the symbol is undefined there, unlike the Jacobi one).
int legendreSymbol(long long a, long long p);
// Jacobi symbol (a/n), n positive odd.  Returns -1, 0 or 1.
int jacobiSymbol(long long a, long long n);

// Smallest primitive root modulo the prime p.
bool primitiveRoot(long long p, long long* out);

bool fibonacciNumber(unsigned long long n, long long* out);
bool lucasNumber(unsigned long long n, long long* out);

// ---------------------------------------------------------------- recurrences

// a_n = c0*a_{n-1} + c1*a_{n-2} + ... + c_{k-1}*a_{n-k}
// Initial values are a_0 ... a_{k-1}.  Uses polynomial exponentiation modulo
// the characteristic polynomial, O(k^2 log n), with exact Rational arithmetic.
bool linearRecurrenceNth(const std::vector<ode::Rational>& coefficients,
                         const std::vector<ode::Rational>& initial,
                         unsigned long long n, ode::Rational* out);

struct ClosedForm {
    bool ok{false};
    ode::Ex expression;
    std::string plain;
    std::string latex;
    std::string note;
};

// Closed form for a constant-coefficient recurrence.  Supported exactly:
// distinct or repeated rational roots, and one irreducible quadratic factor
// (real surds or a complex-conjugate pair).  A higher-degree mixture that
// cannot be factored is reported honestly with ok == false.
ClosedForm solveLinearRecurrence(
    const std::vector<ode::Rational>& coefficients,
    const std::vector<ode::Rational>& initial);

// Closed form of a_n = c_1 a_{n-1} + ... + c_k a_{n-k} + f(n) r^n, where f is
// a rational polynomial written with ascending coefficients and r = base.
// The particular solution is r^n n^s g(n) with s the multiplicity of r in the
// characteristic polynomial and deg g = deg f.  `particular` receives g and
// `shift` receives s; both are optional.
bool solveForcedLinearRecurrence(
    const std::vector<ode::Rational>& coefficients,
    const std::vector<ode::Rational>& initial,
    const std::vector<ode::Rational>& forcing, const ode::Rational& base,
    ClosedForm* form, std::vector<ode::Rational>* particular = nullptr,
    int* shift = nullptr);

// The first `count` terms of the forced recurrence, and one term by ring
// buffer, both exact.  The caller caps `count`/`n`.
bool linearRecurrenceTermsForced(
    const std::vector<ode::Rational>& coefficients,
    const std::vector<ode::Rational>& initial,
    const std::vector<ode::Rational>& forcing, const ode::Rational& base,
    unsigned long long count, std::vector<ode::Rational>* out);
bool linearRecurrenceNthForced(
    const std::vector<ode::Rational>& coefficients,
    const std::vector<ode::Rational>& initial,
    const std::vector<ode::Rational>& forcing, const ode::Rational& base,
    unsigned long long n, ode::Rational* out);

// Berlekamp–Massey over a prime field.  Returns c1..ck with
// s[n] = c1*s[n-1] + ... + ck*s[n-k], or an empty vector for the zero
// sequence.
std::vector<long long> berlekampMassey(const std::vector<long long>& sequence,
                                       long long modulus);

// The same synthesis over the rationals.  Useful for exact sequence data.
std::vector<ode::Rational> berlekampMasseyRational(
    const std::vector<ode::Rational>& sequence);

// Rational ordinary generating function P(x)/Q(x) for a recurrence:
// Q(x) = 1 - c1*x - ... - ck*x^k, and P is fixed by the initial values.
bool recurrenceGeneratingFunction(
    const std::vector<ode::Rational>& coefficients,
    const std::vector<ode::Rational>& initial, std::vector<ode::Rational>* p,
    std::vector<ode::Rational>* q);

struct PartialFractionTerm {
    ode::Rational root;   // pole at x = 1/root
    int power{1};         // exponent of (1 - root*x)
    ode::Rational coefficient;
};

// Exact partial fractions of P(x)/Q(x) when Q(0) != 0 and Q splits into
// rational linear factors: P/Q = sum coefficient/(1 - root*x)^power.
// Returns false when a factor is not linear over the rationals (an
// irreducible quadratic, for example); the caller then keeps the closed form
// without the expansion.  Zero coefficients are omitted.
bool partialFractionDecomposition(const std::vector<ode::Rational>& p,
                                  const std::vector<ode::Rational>& q,
                                  std::vector<PartialFractionTerm>* terms);

// ---------------------------------------------------------------- logic

enum class BoolKind { Var, Const, Not, And, Or, Xor, Implies, Iff };

struct BoolExpr;
using BoolExprPtr = std::shared_ptr<const BoolExpr>;

struct BoolExpr {
    BoolKind kind{BoolKind::Const};
    int var{-1};
    bool constant{false};
    std::vector<BoolExprPtr> args;
};

// Parse a propositional formula with ! ~ & | ^ -> <-> and parentheses.
// Identifiers are variables in first-appearance order.
BoolExprPtr parseBoolFormula(const std::string& text,
                             std::vector<std::string>* variables,
                             std::string* error);

struct TruthTable {
    std::vector<std::string> variables;
    std::vector<std::vector<int>> assignments;
    std::vector<int> outputs;
    bool tautology{false};
    bool contradiction{false};
    bool satisfiable{false};
};

// n <= 12 guard.  Returns false with a diagnostic when the formula is invalid
// or has more than twelve variables.
bool truthTable(const std::string& formula, TruthTable* out, std::string* error);
std::string canonicalDnf(const TruthTable& table);
std::string canonicalCnf(const TruthTable& table);
// Exact minimum sum-of-products via Quine–McCluskey for n <= 6.
std::string minimalSop(const TruthTable& table);
// Exact minimum product-of-sums: Quine–McCluskey on the complement.
std::string minimalPos(const TruthTable& table);
// Karnaugh map for n <= 4, with Gray-code row and column labels.
std::string karnaughMap(const TruthTable& table);

// Compare two formulas over the union of their variables.  On a mismatch the
// first differing assignment is written to `counterexample` in the form
// "p=1, q=0".  Returns false only when a formula does not parse or the union
// has more than twelve variables.
bool booleanEquivalent(const std::string& first, const std::string& second,
                       bool* equivalent, std::string* counterexample,
                       std::string* error);

// ---------------------------------------------------------------- relations

struct RelationAnalysis {
    int n{0};
    bool reflexive{false};
    bool irreflexive{false};
    bool symmetric{false};
    bool antisymmetric{false};
    bool transitive{false};
    bool equivalence{false};
    bool partialOrder{false};
    bool totalOrder{false};
    std::vector<std::vector<int>> transitiveClosure;
    std::vector<std::vector<int>> equivalenceClasses;
    std::vector<std::pair<int, int>> hasseEdges;
    std::vector<int> minimal;
    std::vector<int> maximal;
    std::vector<int> least;
    std::vector<int> greatest;
    bool lattice{false};
};

// `matrix` is a square 0/1 relation matrix.  Warshall closure, order theory
// and a Hasse cover are computed from the matrix, never from a second copy.
bool analyzeRelation(const std::vector<std::vector<int>>& matrix,
                     RelationAnalysis* out);

// ---------------------------------------------------------------- graphs

struct WeightedEdge {
    int from{0};
    int to{0};
    long long weight{1};
};

// Kruskal's decision trace: each edge in sorted order with whether it joined
// two components and the running total of accepted weights.
struct KruskalRound {
    WeightedEdge edge;
    bool accepted{false};
    long long total{0};
};

bool kruskalRounds(int n, const std::vector<WeightedEdge>& edges,
                   std::vector<KruskalRound>* rounds,
                   std::vector<WeightedEdge>* mst, long long* total_weight);

// Dijkstra's settlement trace: after each vertex is finalised its outgoing
// edges are relaxed, and the whole distance row is recorded.
struct DijkstraRound {
    int settled{0};
    std::vector<long long> distance;
};

bool dijkstraRounds(int n, const std::vector<WeightedEdge>& edges, int source,
                    std::vector<DijkstraRound>* rounds,
                    std::vector<long long>* distance, std::vector<int>* parent);

bool dijkstra(int n, const std::vector<WeightedEdge>& edges, int source,
              std::vector<long long>* distance, std::vector<int>* parent);

// Breadth-first and depth-first discovery from `source` over directed edges.
// Neighbours are visited in ascending vertex order, so the trace is
// deterministic for any edge order.  `frontier` is the queue (BFS) or the
// active recursion path (DFS) recorded after each discovery.
struct TraversalTrace {
    std::vector<int> order;
    std::vector<int> parent;
    std::vector<std::vector<int>> frontier;
};

bool breadthFirstTrace(int n, const std::vector<std::pair<int, int>>& edges,
                       int source, TraversalTrace* trace);
bool depthFirstTrace(int n, const std::vector<std::pair<int, int>>& edges,
                     int source, TraversalTrace* trace);

// Depth-first search over the whole graph with timestamps and edge classes.
// `first_root` is visited first and the remaining vertices follow in ascending
// order, so the forest is deterministic.  Class kinds are 0 tree, 1 back,
// 2 forward and 3 cross.  `topological` is the reverse postorder and is filled
// only for a DAG.
struct DfsEdgeClass {
    int from{0};
    int to{0};
    int kind{0};
};

struct DepthFirstOrder {
    std::vector<int> discovery;
    std::vector<int> finish;
    std::vector<int> parent;
    std::vector<int> postorder;
    std::vector<DfsEdgeClass> classes;
    bool acyclic{true};
    std::vector<int> topological;
};

bool depthFirstOrder(int n, const std::vector<std::pair<int, int>>& edges,
                     int first_root, DepthFirstOrder* order);

// Returns true when distances are final; `negative_cycle` reports a reachable
// cycle of negative total weight.
bool bellmanFord(int n, const std::vector<WeightedEdge>& edges, int source,
                 std::vector<long long>* distance, std::vector<int>* parent,
                 bool* negative_cycle);

// One full relaxation pass, for the step-by-step trace table.
struct BellmanFordRound {
    std::vector<long long> distance;
    bool changed{false};
};

// Same relaxation as `bellmanFord`, but keeps the distance vector after every
// pass (including the pass that changes nothing).
bool bellmanFordRounds(int n, const std::vector<WeightedEdge>& edges,
                       int source, std::vector<BellmanFordRound>* rounds,
                       std::vector<long long>* distance,
                       std::vector<int>* parent, bool* negative_cycle);

// All-pairs shortest paths; `distance[i][j]` is LLONG_MAX when j is
// unreachable from i.  A negative cycle is reported when some diagonal entry
// becomes negative.
bool floydWarshall(int n, const std::vector<WeightedEdge>& edges,
                   std::vector<std::vector<long long>>* distance,
                   bool* negative_cycle);

bool kruskal(int n, const std::vector<WeightedEdge>& edges,
             std::vector<WeightedEdge>* mst, long long* total_weight);

// Prim's algorithm on the same undirected edge list, started at vertex 0.
// The tree is returned in the order Prim adds it; ties are broken by
// (weight, from, to) so the order is reproducible.
bool prim(int n, const std::vector<WeightedEdge>& edges,
          std::vector<WeightedEdge>* mst, long long* total_weight);

struct FlowEdge {
    int from{0};
    int to{0};
    long long capacity{0};
    long long flow{0};
};

// Edmonds–Karp maximum flow.  Parallel edges keep separate flows, so the sum
// of `edges[i].flow` equals `*max_flow`.  A self-loop carries no s-t flow.
bool edmondsKarp(int n, std::vector<FlowEdge>* edges, int source, int sink,
                 long long* max_flow);

// The minimum s-t cut read off a maximum flow: the vertices reachable from
// `source` in the residual network (capacity - flow forward, flow backward),
// and the forward edges that leave that set.  `value` is the cut capacity,
// which equals the maximum flow.
struct MinCut {
    long long value{0};
    std::vector<int> sourceSide;
    std::vector<WeightedEdge> cutEdges;
};
bool minCutFromFlow(int n, const std::vector<FlowEdge>& edges, int source,
                    int sink, MinCut* cut);

std::vector<std::vector<int>> stronglyConnectedComponents(
    int n, const std::vector<std::pair<int, int>>& edges);

std::vector<std::pair<int, int>> bridges(
    int n, const std::vector<std::pair<int, int>>& edges);

bool isConnectedUndirected(int n, const std::vector<std::pair<int, int>>& edges);

// Kirchhoff's Matrix-Tree Theorem through a fraction-free Bareiss
// determinant.  `adjacency` must be square, symmetric and non-negative;
// entries are edge multiplicities.  Refuses malformed input or an overflow
// instead of wrapping.
bool kirchhoffSpanningTrees(int n,
                            const std::vector<std::vector<long long>>& adjacency,
                            long long* trees);

bool hasEulerianCircuit(int n, const std::vector<std::pair<int, int>>& edges,
                        bool* out);
bool isBipartite(int n, const std::vector<std::pair<int, int>>& edges,
                 bool* out);

// DSATUR backtracking for small graphs.  Returns the chromatic number, or -1
// when it exceeds `max_colors`, the graph has more than 24 vertices, or the
// node budget is exhausted.
int chromaticNumberSmall(int n, const std::vector<std::pair<int, int>>& edges,
                         int max_colors = 6);
// Held–Karp reachability over vertex subsets.  A simple cycle needs at least
// three vertices, so `n < 3` answers false; more than 20 vertices is refused.
bool hasHamiltonianCycle(int n, const std::vector<std::pair<int, int>>& edges,
                         bool* out);

// ---------------------------------------------------------------- groups

// A permutation of 0..degree-1.  Cycle notation in the UI is 1-based.
struct Permutation {
    std::vector<int> image;
};

// Parses "(1 2 3)(4 5)" or a bare "1 2 3"; "()", "e" and "id" are the
// identity.  Products are composed right to left, so "(1 2)(2 3)" is the
// standard product.  Refuses a point outside 1..degree, a repeated point in
// one cycle and unbalanced parentheses.
bool parsePermutationCycles(const std::string& text, int degree,
                            Permutation* out);
// (left * right)(x) = left(right(x)).
Permutation composePermutations(const Permutation& left,
                                const Permutation& right);
Permutation inversePermutation(const Permutation& permutation);
bool permutationsEqual(const Permutation& a, const Permutation& b);
// Nontrivial cycles in increasing order; "()" for the identity.
std::string permutationCycleNotation(const Permutation& permutation);
// Order and sign from the cycle type; +1 is even, -1 is odd.
int permutationOrder(const Permutation& permutation);
int permutationParity(const Permutation& permutation);

// A finite group as a Cayley table: labels[i] is the printed element and
// product[i][j] is the index of labels[i] * labels[j].
struct GroupTable {
    std::string family;
    std::vector<std::string> labels;
    std::vector<std::vector<int>> product;
    int identity{0};
    int parameter{0};
    bool abelian{false};
};

// Families: "zn" (additive, 2..12), "znstar" (units, order at most 16),
// "sn" (degree 1..4) and "dn" (2n symmetries, n 1..6).  A family outside its
// cap is refused rather than truncated.
bool buildGroupTable(const std::string& family, int parameter,
                     GroupTable* out);
bool groupIsAbelian(const GroupTable& table);
// Least k >= 1 with element^k = identity.  False only for a malformed table.
bool elementOrder(const GroupTable& table, int element, int* order);
// Closure of the given generators under the operation, sorted by index.
bool generatedSubgroup(const GroupTable& table,
                       const std::vector<int>& generators,
                       std::vector<int>* elements);

// The first failing axiom of a user-supplied table, with a concrete witness.
struct GroupAxiomWitness {
    std::string axiom;
    std::string witness;
};

// Checks closure, associativity, identity and inverses on a square table of
// labels 0..m-1 (m <= 8).  On success `out` is the group table; otherwise
// `failure` names the axiom and the elements that break it.
bool verifyGroupTable(const std::vector<std::vector<int>>& rows,
                      GroupTable* out, GroupAxiomWitness* failure);

} // namespace discrete
} // namespace infinit
