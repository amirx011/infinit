// infinit — exact equation solver plugin: declarations shared inside the solveset domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "kernel/plugins.hpp"

#include "algebra/equations/internal.hpp"
#include "kernel/plugin_util.hpp"

#include "calc_kernel/core/plugin.hpp"
#include "foundation/numeric/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <vector>

namespace calc_kernel {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace solveset_detail {

using detail::Ex;

using ode::Poly;

using ode::Rational;

std::optional<double> tryApprox(const Ex& e);

Ex evaluateDerivatives(const Ex& e, const std::string& var);

double approx(const Ex& e);

bool isZeroExact(const Ex& e);

bool sameValue(const Ex& a, const Ex& b);

void dedupeRoots(std::vector<Ex>& roots);

bool verifiesAt(const Ex& expr, const std::string& var, const Ex& root);

std::string rationalText(const Rational& r);

Ex realOddRoot(const Ex& base, long long degree);

Ex cubeRoot(const Ex& e);

std::vector<Ex> solveCubic(const Rational& a, const Rational& b,
                           const Rational& c, const Rational& d);

std::vector<Ex> solvePurePower(const Ex& eq, const std::string& var, int n);

// Complex-domain polynomial solving.  Returns false when the equation is not
// a polynomial in var.  exact is false only when the roots are numerical.
bool solveComplexPolynomial(const Ex& eq, const std::string& var,
                            std::vector<Ex>& roots, bool& exact);

// ----------------------------------------------------------------- trig sets
struct TrigSolution {
    bool ok{false};
    std::string variable;
    Ex arg;       // u(x) = arg
    Ex slope;     // coefficient of x in arg
    Ex offset;    // constant part
    std::string family;
};

bool linearArg(const Ex& arg, const std::string& var, Ex* slope, Ex* offset);

bool emptyRealSolutionSet(SolveOutcome* out);

Ex piTimes(long long n, long long d);

Ex specialInverse(const std::string& fname, const Ex& c);

SolveOutcome solveTrig(const SolveRequest& req, const Ex& lhs, const Ex& rhs,
                       const std::string& var);

SolveOutcome solveNumericTrigEquation(const SolveRequest& req, const Ex& lhs,
                                      const Ex& rhs, const std::string& var);

SolveOutcome solveInverseTrigEquation(const SolveRequest& req, const Ex& lhs,
                                      const Ex& rhs, const std::string& var);

bool isConstPositive(const Ex& e);

Ex findTranscendentalAtom(const Ex& e, const std::string& var);

Ex exactLog(const Ex& value, bool* ok);

Ex exactPowerLog(const Ex& base, const Ex& value, bool* ok);

std::vector<Ex> solveThroughPoly(const Ex& f, const std::string& var);

Ex twoRadicalPolynomial(const Ex& diff, const std::string& var);

std::vector<Ex> solveEvenPoly(const Poly& p, const std::string& var);

Ex normalizeRadicals(const Ex& e);

bool linearExponent(const Ex& arg, const std::string& var, Rational* k, Ex* b);

struct ExpAtomInfo {
    Ex atom;
    Ex base; // Sym("e") for exp(...)
    Rational k;
    Ex b;
};

bool collectExpAtoms(const Ex& e, const std::string& var,
                     std::vector<ExpAtomInfo>* atoms);

Ex numeratorOf(const Ex& t);

bool finalizeTranscendental(const SolveRequest& req, const Ex& eq,
                            const std::string& var, std::vector<Ex> candidates,
                            SolveOutcome* out);

bool emptyRealSolutionSet(SolveOutcome* out);

bool solveExponentialPolynomial(const SolveRequest& req, const Ex& eq,
                                const std::string& var, SolveOutcome* out);

// ------------------------------------------------------------ log equations
struct LogTermInfo {
    Ex atom;
    Ex arg;
    Ex coefficient;
};

bool splitLogTerm(const Ex& term, const std::string& var, LogTermInfo* info);

Ex dropIndependentFactors(const Ex& e, const std::string& var);

bool solveLogEquation(const SolveRequest& req, const Ex& eq,
                      const std::string& var, SolveOutcome* out);

bool solveAbsEquation(const SolveRequest& req, const Ex& eq,
                      const std::string& var, SolveOutcome* out);

bool finalizeTranscendental(const SolveRequest& req, const Ex& eq,
                            const std::string& var, std::vector<Ex> candidates,
                            SolveOutcome* out);

bool solveHyperbolicEquation(const SolveRequest& req, const Ex& eq,
                             const std::string& var, SolveOutcome* out);

bool solveTranscendentalEquation(const SolveRequest& req, const Ex& eq,
                                 const std::string& var, SolveOutcome* out);

int sturmVariations(const std::vector<Poly>& seq, bool plusInfinity);

int sturmRealRootCount(const Poly& p0);

struct RootEntry {
    Ex at;
    int mult = 1;
};

int rootMultiplicity(const Poly& p0, const Ex& r);

bool collectExactRoots(const Poly& p0, std::vector<RootEntry>* roots);

void addSignedFactor(const Ex& base, const Rational& power,
                     std::vector<Ex>* num, std::vector<Ex>* den);

void splitRationalFactors(const Ex& e, std::vector<Ex>* num, std::vector<Ex>* den);

struct IntervalPiece {
    Ex lo;
    Ex hi;
    bool unboundedLow = false;
    bool unboundedHigh = false;
    bool lowClosed = false;
    bool highClosed = false;
    bool point = false;
};

std::string signChartSet(const Ex& numerator, const Ex& denominator,
                         const std::string& var, const std::string& relation);

std::string solvePolynomialInequality(const Ex& diff, const std::string& var,
                                      const std::string& relation);

void collectAbsAtoms(const Ex& e, std::vector<Ex>* atoms);

bool solveAbsInequality(const SolveRequest& req, const Ex& f,
                        const std::string& var, const std::string& relation,
                        SolveOutcome* out);

bool solveRadicalSubstitution(const Ex& f, const std::string& var,
                              std::vector<Ex>* roots);

// ------------------------------------------------------------------ solver

std::unique_ptr<ISolverPlugin> makeSolvesetPluginImpl();

} // namespace solveset_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace calc_kernel
