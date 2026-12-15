// Infinit Lab — exact discrete mathematics engines: declarations shared inside the discrete domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "infinit/discrete.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace infinit {
namespace discrete {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace detail {

using ode::Rational;

using ode::mulOverflows;

using ode::addOverflows;

using ode::subOverflows;

bool checkedAdd(long long a, long long b, long long* out);

bool checkedSub(long long a, long long b, long long* out);

bool checkedMul(long long a, long long b, long long* out);

// Every table below is indexed by a caller-supplied n.  Sizing a vector with
// n + 1 is undefined once n reaches LLONG_MAX, and a huge n would ask the
// allocator for terabytes either way.  The cap keeps the request finite; the
// tables themselves still refuse the first value that leaves int64.
constexpr long long kMaxTableSize = 1LL << 16;

bool tableIndexFits(long long n);

// Graph routines size several vectors by the vertex count and several of them
// recurse per vertex.  A caller can pass any int, so a huge count must be
// refused before it reaches the allocator or the call stack.
constexpr int kMaxGraphVertices = 1 << 13;

constexpr std::size_t kMaxRelationSize = 512;

// Held–Karp needs 2^n words; above twenty vertices the table, not the answer,
// is the expensive part.
constexpr int kMaxHamiltonianVertices = 20;

bool graphSizeFits(int n);

int popcount32(unsigned value);

long long floorSqrt(unsigned long long n);

std::vector<long long> divisorsOf(long long n);

unsigned long long mulModUnsigned(unsigned long long a, unsigned long long b,
                                  unsigned long long m);

unsigned long long powModUnsigned(unsigned long long a, unsigned long long e,
                                  unsigned long long m);

bool isPrimeUnsigned(unsigned long long n);

bool millerRabinWitnessUnsigned(unsigned long long n, unsigned long long* witness);

unsigned long long pollardBrent(unsigned long long n);

void factorUnsigned(unsigned long long n, std::map<unsigned long long, int>& out,
                    int depth = 0);

bool factorizationUnsigned(unsigned long long n,
                           std::map<unsigned long long, int>* out);

// ----------------------------------------------------------- rational linear
using Matrix = std::vector<std::vector<Rational>>;

bool solveRationalSystem(Matrix a, std::vector<Rational> b,
                         std::vector<Rational>* x);

// ------------------------------------------------------- recurrence helpers
using Poly = std::vector<Rational>;

Poly multiplyReduce(const Poly& a, const Poly& b,
                    const std::vector<Rational>& characteristic);

// Rational root extraction from an integer polynomial (ascending order).
struct Root { Rational value; int multiplicity; };

bool integerCoefficients(const Poly& p, std::vector<long long>* out);

Rational evalIntegerPoly(const std::vector<long long>& p, const Rational& x);

bool deflateIntegerPoly(std::vector<long long>* p, const Rational& root);

std::vector<Root> rationalRoots(const Poly& polynomial);

bool rationalRootsComplete(const std::vector<Root>& roots, int degree);

ode::Ex powN(const ode::Ex& base, int power);

bool fibonacciPair(unsigned long long n, long long* fn, long long* fn1,
                   bool require_next);

// ------------------------------------------------ complex root factors
//
// rationalRoots() only reports rational roots.  When the characteristic
// polynomial still has degree >= 2 after those roots are removed, the rest is
// split into exact monic quadratic factors.  A quadratic with a negative
// discriminant contributes a conjugate pair r e^{±iθ}; its general solution is
// r^n (A cos nθ + B sin nθ), lifted by n^t for a repeated factor.  The
// constants A and B are recovered numerically from the initial values because
// they are usually irrational, while the roots and the exponent r stay exact.
struct QuadraticFactor {
    Rational b, c;
    int multiplicity{1};
};

bool deflateQuadratic(std::vector<long long>* polynomial, long long b,
                      long long c);

bool numericPolynomialRoots(const std::vector<long long>& polynomial,
                            std::vector<std::complex<double>>* roots);

bool factorCharacteristic(const Poly& polynomial,
                          std::vector<Root>* linear,
                          std::vector<QuadraticFactor>* quadratics);

struct BasisTerm {
    enum Kind { RationalRoot, RealSurd, ComplexCos, ComplexSin };
    Kind kind{RationalRoot};
    Rational root;
    Rational b, c;
    int sign{1};
    int power{0};
};

bool numericBasisValue(const BasisTerm& term, long long n, double* out);

bool solveNumericSystem(std::vector<std::vector<double>> matrix,
                        std::vector<double> rhs, std::vector<double>* out);

ode::Ex rationalConstant(double value);

ClosedForm complexFactorClosedForm(const std::vector<Rational>& initial,
                                   const std::vector<BasisTerm>& basis);

Rational rationalPower(const Rational& base, long long exponent);

Rational binomialSmall(long long n, long long k);

int rootMultiplicity(const std::vector<Rational>& coefficients,
                     const Rational& root);

Rational forcingPolynomial(const std::vector<Rational>& forcing, long long n);

Poly multiplyPolynomials(const Poly& a, const Poly& b);

// ---------------------------------------------------------------- logic
struct BoolParser {
    const std::string& text;
    std::size_t pos{0};
    std::vector<std::string>* variables{nullptr};
    std::string* error{nullptr};

    void skip() {
        while (pos < text.size() &&
               std::isspace(static_cast<unsigned char>(text[pos])))
            ++pos;
    }

    bool consume(const std::string& token) {
        skip();
        if (text.compare(pos, token.size(), token) != 0) return false;
        pos += token.size();
        return true;
    }

    void fail(const std::string& message) {
        if (error && error->empty()) *error = message;
    }

    int variableIndex(const std::string& name) {
        for (std::size_t i = 0; i < variables->size(); ++i)
            if ((*variables)[i] == name) return static_cast<int>(i);
        variables->push_back(name);
        return static_cast<int>(variables->size() - 1);
    }

    BoolExprPtr make(BoolKind kind, std::vector<BoolExprPtr> args = {}) {
        auto node = std::make_shared<BoolExpr>();
        node->kind = kind;
        node->args = std::move(args);
        return node;
    }

    BoolExprPtr parse() {
        BoolExprPtr result = parseIff();
        skip();
        if (pos != text.size()) fail("unexpected token");
        return result;
    }

    BoolExprPtr parseIff() {
        BoolExprPtr left = parseImplies();
        while (true) {
            skip();
            if (!consume("<->")) break;
            left = make(BoolKind::Iff, {left, parseImplies()});
        }
        return left;
    }

    BoolExprPtr parseImplies() {
        BoolExprPtr left = parseOr();
        skip();
        if (consume("->")) return make(BoolKind::Implies, {left, parseImplies()});
        return left;
    }

    BoolExprPtr parseOr() {
        BoolExprPtr left = parseXor();
        while (true) {
            skip();
            if (consume("||")) {
                left = make(BoolKind::Or, {left, parseXor()});
            } else if (pos < text.size() && text[pos] == '|' &&
                       !(pos + 1 < text.size() && text[pos + 1] == '|')) {
                ++pos;
                left = make(BoolKind::Or, {left, parseXor()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseXor() {
        BoolExprPtr left = parseAnd();
        while (true) {
            skip();
            if (consume("^")) {
                left = make(BoolKind::Xor, {left, parseAnd()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseAnd() {
        BoolExprPtr left = parseNot();
        while (true) {
            skip();
            if (consume("&&")) {
                left = make(BoolKind::And, {left, parseNot()});
            } else if (pos < text.size() && text[pos] == '&' &&
                       !(pos + 1 < text.size() && text[pos + 1] == '&')) {
                ++pos;
                left = make(BoolKind::And, {left, parseNot()});
            } else {
                break;
            }
        }
        return left;
    }

    BoolExprPtr parseNot() {
        skip();
        if (pos < text.size() && (text[pos] == '!' || text[pos] == '~')) {
            ++pos;
            return make(BoolKind::Not, {parseNot()});
        }
        return parsePrimary();
    }

    BoolExprPtr parsePrimary() {
        skip();
        if (pos >= text.size()) {
            fail("unexpected end of formula");
            return nullptr;
        }
        if (text[pos] == '(') {
            ++pos;
            BoolExprPtr inner = parseIff();
            skip();
            if (pos >= text.size() || text[pos] != ')') {
                fail("missing closing parenthesis");
                return nullptr;
            }
            ++pos;
            return inner;
        }
        if (std::isdigit(static_cast<unsigned char>(text[pos]))) {
            const char c = text[pos++];
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = c != '0';
            return node;
        }
        if (!(std::isalpha(static_cast<unsigned char>(text[pos])) ||
              text[pos] == '_')) {
            fail("expected a variable");
            return nullptr;
        }
        const std::size_t start = pos;
        while (pos < text.size() &&
               (std::isalnum(static_cast<unsigned char>(text[pos])) ||
                text[pos] == '_'))
            ++pos;
        const std::string name = text.substr(start, pos - start);
        if (name == "true" || name == "True" || name == "T") {
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = true;
            return node;
        }
        if (name == "false" || name == "False" || name == "F") {
            auto node = std::make_shared<BoolExpr>();
            node->kind = BoolKind::Const;
            node->constant = false;
            return node;
        }
        auto node = std::make_shared<BoolExpr>();
        node->kind = BoolKind::Var;
        node->var = variableIndex(name);
        return node;
    }
};

bool evalBool(const BoolExprPtr& node, const std::vector<int>& assignment);

std::string literal(const TruthTable& table, std::size_t var, bool positive);

struct CoverCube {
    int value{0};
    int dash{0};
    bool operator<(const CoverCube& other) const {
        return value != other.value ? value < other.value : dash < other.dash;
    }
};

std::vector<CoverCube> minimumCover(const TruthTable& table, int desired);

std::string renderCube(const TruthTable& table, const CoverCube& cube,
                       bool positive);

std::vector<int> grayOrder(std::size_t width);

std::string bitsOf(int value, std::size_t width);

bool evaluateWithNames(const BoolExprPtr& expr,
                       const std::vector<std::string>& names,
                       const std::vector<std::string>& order,
                       const std::vector<int>& assignment);

// ---------------------------------------------------------------- graphs
struct Dsu {
    std::vector<int> parent, rank;
    explicit Dsu(int n) : parent(static_cast<std::size_t>(n)), rank(static_cast<std::size_t>(n), 0) {
        std::iota(parent.begin(), parent.end(), 0);
    }
    int find(int x) {
        while (parent[static_cast<std::size_t>(x)] != x) {
            parent[static_cast<std::size_t>(x)] =
                parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
            x = parent[static_cast<std::size_t>(x)];
        }
        return x;
    }
    bool unite(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) return false;
        if (rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)])
            std::swap(a, b);
        parent[static_cast<std::size_t>(b)] = a;
        if (rank[static_cast<std::size_t>(a)] == rank[static_cast<std::size_t>(b)])
            ++rank[static_cast<std::size_t>(a)];
        return true;
    }
};

struct Tarjan {
    int n;
    const std::vector<std::vector<int>>& adjacency;
    std::vector<int> index, low, stack;
    std::vector<char> onStack;
    int counter{0};
    std::vector<std::vector<int>> components;

    Tarjan(int n_, const std::vector<std::vector<int>>& adj)
        : n(n_), adjacency(adj), index(static_cast<std::size_t>(n_), -1),
          low(static_cast<std::size_t>(n_), 0),
          onStack(static_cast<std::size_t>(n_), 0) {}

    void dfs(int v) {
        index[static_cast<std::size_t>(v)] = low[static_cast<std::size_t>(v)] = counter++;
        stack.push_back(v);
        onStack[static_cast<std::size_t>(v)] = 1;
        for (int w : adjacency[static_cast<std::size_t>(v)]) {
            if (index[static_cast<std::size_t>(w)] < 0) {
                dfs(w);
                low[static_cast<std::size_t>(v)] =
                    std::min(low[static_cast<std::size_t>(v)],
                             low[static_cast<std::size_t>(w)]);
            } else if (onStack[static_cast<std::size_t>(w)]) {
                low[static_cast<std::size_t>(v)] =
                    std::min(low[static_cast<std::size_t>(v)],
                             index[static_cast<std::size_t>(w)]);
            }
        }
        if (low[static_cast<std::size_t>(v)] == index[static_cast<std::size_t>(v)]) {
            std::vector<int> component;
            while (true) {
                const int w = stack.back();
                stack.pop_back();
                onStack[static_cast<std::size_t>(w)] = 0;
                component.push_back(w);
                if (w == v) break;
            }
            std::sort(component.begin(), component.end());
            components.push_back(std::move(component));
        }
    }

    void run() {
        for (int v = 0; v < n; ++v)
            if (index[static_cast<std::size_t>(v)] < 0) dfs(v);
    }
};

void bridgeDfs(int v, int parentEdge, int n,
               const std::vector<std::vector<std::pair<int, int>>>& adjacency,
               std::vector<int>& disc, std::vector<int>& low, int& timer,
               std::vector<std::pair<int, int>>& result);

bool bareissDeterminant(std::vector<std::vector<long long>> matrix,
                        long long* determinant);

bool buildTraversalAdjacency(
    int n, const std::vector<std::pair<int, int>>& edges,
    std::vector<std::vector<int>>* adjacency);

std::string groupTrim(std::string text);

bool groupIsDigit(char c);

} // namespace detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace discrete
} // namespace infinit
