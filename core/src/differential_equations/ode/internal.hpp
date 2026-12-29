// infinit — ordinary differential equation solver: declarations shared inside the ode domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "foundation/expression/expr.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/model/solver.hpp"
#include "foundation/numeric/numeric.hpp"
#include "differential_equations/numerical/ode_numeric.hpp"
#include "analysis/special_functions/special_functions.hpp"
#include "foundation/presentation/localize.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <complex>
#include <functional>
#include <numeric>
#include <set>
#include <utility>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace ode_detail {

// ---------------------------------------------------------------- helpers
Ex determinant(std::vector<std::vector<Ex>> m);

bool isZero(const Ex& e);

Ex Cst(int i = 1);

size_t exprSize(const Ex& a);

bool dependsOnY(const Ex& e, const std::string& y);

bool isLinearIn(const Ex& e, const std::string& y);

struct ExLess {
    bool operator()(const Ex& a, const Ex& b) const { return compareExpr(a, b) < 0; }
};

struct TermPow {
    Ex exp;   // exponent of y
    Ex coeff; // coefficient
};

bool powerTerms(const Ex& e0, const std::string& y, std::vector<TermPow>& out);

Ex coeffOf(const std::vector<TermPow>& ts, long long exp);

std::string jsonEscapeStr(const std::string& v);

std::string pjson(
    std::initializer_list<std::pair<std::string, std::string>> kv);

void addStepKey(Result& r, const std::string& titleKey, const Ex& math = nullptr,
                        const std::string& noteKey = "", const std::string& params = "",
                        const std::string& noteMath = "");

void addCheckKey(Result& r, const std::string& nameKey, bool ok,
                        const std::string& detailKey = "", const std::string& params = "");

bool solveRationalSystem(std::vector<std::vector<Ex>> M, std::vector<Ex> rhs,
                                std::vector<Ex>& out);

struct Builder {
    Result& r;
    OdeOptions opt;
    bool en = true;
    std::string x, y;
    Ex X, Y, P;

    Builder(Result& res, const OdeOptions& o) : r(res), opt(o), x(o.x), y(o.y) {
        en = o.lang != "fa";
        X = Sym(x); Y = Sym(y);
        P = Deriv(Y, x, 1);
    }

    void step(const std::string& titleKey, const Ex& math, const std::string& noteKey = "",
              const std::string& params = "", const std::string& noteMath = "") {
        if (!opt.steps) return;
        Step s;
        s.titleKey = titleKey;
        s.math = math;
        s.noteKey = noteKey;
        s.params = params;
        s.noteMath = noteMath;
        r.steps.push_back(std::move(s));
    }
    void text(const std::string& titleKey, const std::string& noteKey,
              const std::string& params = "", const std::string& noteMath = "") {
        step(titleKey, nullptr, noteKey, params, noteMath);
    }
    void warn(const std::string& key) { r.warnings.push_back(key); }
    void assume(const std::string& key) { r.assumptions.push_back(key); }
    void check(const std::string& nameKey, bool ok, const std::string& detailKey,
               const std::string& params = "") {
        Check c;
        c.nameKey = nameKey;
        c.ok = ok;
        c.detailKey = detailKey;
        c.params = params;
        r.checks.push_back(std::move(c));
    }
    void fail(const std::string& code, const std::string& params = "") {
        r.ok = false;
        r.errorCode = code;
        r.errorParams = params;
    }
};

Ex expOf(const Ex& e);

Ex lnAbs(const Ex& e);

Ex stripAbs(const Ex& e);

Ex expOfSum(const Ex& arg);

Ex solveLinearODE(const std::string& x, const Ex& Pcoef, const Ex& Q, Ex* muOut = nullptr,
                         Ex* intOut = nullptr);

Ex numeratorOf(const Ex& e);

Ex tryExplicit(const Ex& eq, const std::string& x, const std::string& y,
                      bool allowEvenPower = false, bool keepLogConstant = false);

std::vector<Ex> explicitLogFormulaCandidates(const Ex& eq, const std::string& x,
                                             const std::string& y,
                                             bool allowEvenPower = false);

Result trySimplifiedFallback(const Ex& F, const OdeOptions& opt);

void verifyImplicit(Result& r, const Ex& u, const Ex& M, const Ex& N, const std::string& x,
                           const std::string& y, bool en = true);

bool extractMN(const Ex& F, const std::string& x, const std::string& y, Ex& M, Ex& N);

bool satisfiesRiccati(const Ex& c, const Ex& Pc, const Ex& Q, const Ex& R,
                             const std::string& x, const std::string& y);

std::vector<Ex> particularCandidates(const std::string& x);

Ex findParticular(const Ex& Pc, const Ex& Q, const Ex& R, const std::string& x,
                         const std::string& y, const Ex& yp);

void setSolution(Result& r, const std::string& id, const Ex& sol,
                        bool explicitForm, const Ex& yExpr = nullptr);

bool tryClairautLagrange(Builder& b, const Ex& F, const Ex& p);

Ex oneConstant(const Ex& y);

bool tryRiccati(Builder& b, const Ex& yp, const std::vector<TermPow>& ts);

bool tryBernoulli(Builder& b, const Ex& yp, const std::vector<TermPow>& ts);

bool tryLinear(Builder& b, const Ex& yp, const std::vector<TermPow>& ts);

std::vector<Ex> subCandidates(const Ex& a, const Ex& whole);

Ex denominatorOf(const Ex& e);

bool affineCoeffs(const Ex& e, const std::string& x, const std::string& y,
                         Ex& a, Ex& b, Ex& c);

bool tryAffineHomogeneous(Builder& b, const Ex& yp);

Ex foldLogQuotients(const Ex& e, const std::string& y, const std::string& x);

bool homogeneousForm(const Ex& yp, const std::string& x, const std::string& y,
                            Ex* subOut = nullptr);

bool tryHomogeneous(Builder& b, const Ex& yp);

Ex clearRationalScale(const Ex& e);

bool separableForm(const Ex& yp, const std::string& x, const std::string& y);

bool trySeparable(Builder& b, const Ex& yp);

bool tryLinearSub(Builder& b, const Ex& yp0);

bool exactForm(const Ex& M, const Ex& N, const std::string& x, const std::string& y);

bool linearForm(const std::vector<TermPow>& ts);

bool bernoulliForm(const std::vector<TermPow>& ts);

bool riccatiForm(const std::vector<TermPow>& ts);

bool linearSubForm(const Ex& yp0, const std::string& x, const std::string& y);

std::vector<std::string> firstOrderForms(const Ex& yp, const Ex* M, const Ex* N,
                                                const std::string& x, const std::string& y);

Ex stripAbs(const Ex& e);

bool tryExact(Builder& b, const Ex& F, const Ex& M, const Ex& N, bool fromForm,
                     bool allowIntegratingFactor = true);

bool containsDerivOf(const Ex& e, const std::string& y, const std::string& x);

bool extractLinearODE(const Ex& F, const std::string& y, const std::string& x,
                             std::vector<Ex>& a, Ex& rhs);

Ex constCoeffSolution(const std::vector<Ex>& a, const std::string& x, Builder& b,
                              bool emitGeneral = true);

bool constCoeffBasis(const std::vector<Ex>& a, const std::string& x,
                            std::vector<Ex>& basis);

bool solveRationalSystem(std::vector<std::vector<Ex>> M, std::vector<Ex> rhs,
                                std::vector<Ex>& out);

long long binomialSmall(int n, int k);

Ex intPow(const Ex& base, int e);

Ex diffN(const Ex& g, const std::string& x, int n);

Ex shiftedOperator(const std::vector<Ex>& a, const Ex& k, const Ex& g,
                          const std::string& x);

int characteristicMultiplicity(const std::vector<Ex>& a, const Ex& k, const Ex& b);

bool decomposeForcingTerm(const Ex& term, const std::string& x,
                                 Ex& k, Ex& b, int& trig, Ex& poly);

bool extractTrigCoeffs(const Ex& h, const std::string& x, const Ex& b, int maxDeg,
                              std::vector<Ex>& cc, std::vector<Ex>& ss);

Ex particularForTerm(const std::vector<Ex>& a, const Ex& k, const Ex& b, int trig,
                            const Ex& poly, const std::string& x, Builder& bld, bool en);

bool variationOfParameters(const std::vector<Ex>& a, const Ex& rhs,
                                  const std::string& x, Builder& b, Ex& out);

bool variationOfParametersN(const std::vector<Ex>& a, const Ex& rhs,
                                   const std::string& x, Builder& b, Ex& out);

Ex expandHyperbolic(const Ex& a);

Ex reduceTrigPowers(const Ex& a);

Ex particularSolution(const std::vector<Ex>& a, const Ex& rhs, const std::string& x,
                             Builder& b, bool en);

void suggestDirectMethod(Builder& b, const Ex& F, int order);

std::string freshSymbol(const Ex& F);

int maxOrderOf(const Ex& F, const std::string& x);

Ex reduceMissingX(const Ex& e, const std::string& y, const std::string& x,
                         const std::string& p, bool& ok);

bool solveAutonomousQuadratic(Builder& b, const Ex& F);

Ex reduceMissingY(const Ex& e, const std::string& y, const std::string& x,
                         const std::string& p);

Ex integrateReciprocal(const Ex& p, const std::string& y);

Ex isolatePFromRelation(const Ex& u, const std::string& indep, const std::string& p);

// Equations with no bare y: substitute p = y', so y^(k) = p^(k-1).  The
// reduced equation is one order lower; solve it and integrate p once.
bool solveAutonomousQuadratic(Builder& b, const Ex& F);

bool solveMissingDependent(Builder& b, const Ex& F, int order);

bool solveMissingIndependent(Builder& b, const Ex& F, int order);

bool tryNumericSecondOrder(Builder& b, const Ex& F);

bool cauchyEulerBase(const std::vector<Ex>& a, int n, const std::string& x,
                            Ex& theta, Rational& tau, std::vector<Rational>& d);

struct CharRoot {
    Ex re, im;
    int mult = 1;
    bool cplx = false;
};

bool cauchyEulerCharPoly(const std::vector<Rational>& d, Poly& ch);

bool cauchyEulerRoots(const Poly& ch, std::vector<CharRoot>& roots);

void cauchyEulerBasis(const std::vector<CharRoot>& roots, const Ex& theta,
                             std::vector<Ex>& basis);

bool residualVanishes(const std::vector<Ex>& a, const Ex& rhs, const Ex& y,
                             const std::string& x);

bool solveCauchyEuler(Builder& b, const Ex& F, const std::vector<Ex>& a,
                             const Ex& rhs, int n);

std::vector<std::vector<Ex>> matrixNullspace(std::vector<std::vector<Ex>> M, int n);

Ex polynomialSolution(const std::vector<Ex>& a, const std::string& x, int maxDeg);

Ex legendreP(int n, const Ex& X);

Ex legendreQ(int n, const Ex& X);

double airySeries(double xv, bool bi, int deriv);

Ex chebyshevT(int n, const Ex& X);

Ex chebyshevU(int n, const Ex& X);

Ex hermitePoly(int n, const Ex& X);

Ex laguerrePoly(int n, const Ex& X);

bool solveAugmented(std::vector<std::vector<Ex>> M, std::vector<Ex> b, int n,
                           std::vector<Ex>& out);

Ex polynomialParticular(const std::vector<Ex>& a, const Ex& rhs,
                               const std::string& x);

bool solveSpecialCanonical(Builder& b, const Ex& F, const std::vector<Ex>& a,
                                  const Ex& rhs, int n);

bool solveReductionGuess(Builder& b, const Ex& F, const std::vector<Ex>& a,
                                const Ex& rhs, int n);

bool solveHigherOrder(Builder& b, const Ex& F);

// Human-readable names for the result types the engine can report.  The UI
// prefers its own translation (`ui.type.*`) and falls back to these strings,
// so a missing translation must never produce an empty badge.  The table is
// immutable and shared by every thread.
struct TypeName {
    const char* id;
    const char* en;
};

constexpr TypeName kTypeNames[] = {
    {"separable", "Separable"},
    {"linear", "First-order linear"},
    {"bernoulli", "Bernoulli"},
    {"exact", "Exact"},
    {"homogeneous", "Homogeneous"},
    {"integrating_factor", "Integrating factor"},
    {"riccati", "Riccati"},
    {"clairaut", "Clairaut"},
    {"lagrange", "Lagrange"},
    {"envelope", "Envelope of a family"},
    {"quadrature", "Quadrature"},
    {"direct_integration", "Direct integration"},
    {"linear_sub", "Linear substitution"},
    // Higher-order ODEs.
    {"linear_cc", "Linear, constant coefficients"},
    {"linear_higher", "Linear higher order"},
    {"higher_order", "Higher order"},
    {"reduction_missing_x", "Reduction (x missing)"},
    {"reduction_missing_y", "Reduction (y missing)"},
    {"degenerate", "Degenerate (non-hyperbolic)"},
    {"wronskian", "Wronskian"},
    {"series", "Series solution"},
    // Numerical and applied solvers.
    {"numeric_first_order", "Numerical first order"},
    {"numeric_second_order", "Numerical second order"},
    {"numeric_higher_order", "Numerical higher order"},
    {"predator_prey", "Predator-prey system"},
    {"critical_points", "Critical points & stability"},
    {"unclassified", "Unclassified"},
    // Equilibrium classification.
    {"saddle", "Saddle"},
    {"center", "Centre"},
    {"stable_node", "Stable node"},
    {"unstable_node", "Unstable node"},
    {"stable_spiral", "Stable spiral"},
    {"unstable_spiral", "Unstable spiral"},
    {"stable_degenerate_node", "Stable degenerate node"},
    {"unstable_degenerate_node", "Unstable degenerate node"},
    {"oblique", "Oblique trajectories"},
    {"orthogonal", "Orthogonal trajectories"},
    // Calculus workbenches.
    {"behaviour", "Function behaviour"},
    {"tangent", "Tangent line"},
    {"optimize", "Optimisation"},
    {"related_rates", "Related rates"},
    {"mvt", "Mean value theorem"},
    {"cauchy", "Cauchy's mean value theorem"},
    {"lhopital", "L'Hopital's rule"},
    {"maclaurin", "Maclaurin series"},
    {"taylor", "Taylor series"},
    {"arc_length", "Arc length"},
    {"volume", "Volume of revolution"},
    {"area", "Area between two curves"},
    {"partial", "Partial derivative"},
    {"derivative", "Derivative"},
    {"derivative_implicit", "Implicit derivative"},
    {"integral", "Indefinite integral"},
    {"integral_definite", "Definite integral"},
    {"integral_multiple", "Multiple integral"},
    {"integral_multiple_definite", "Definite multiple integral"},
    {"limit", "Limit"},
    {"continuity", "Continuity"},
    // Algebra and linear algebra.
    {"equation", "Equation solution"},
    {"expression", "Simplified expression"},
    {"factored", "Factored form"},
    {"matrix", "Matrix"},
    {"format", "Formatted expression"},
    {"parse", "Parsed expression"},
    {"linear_system", "Linear system"},
    // PDE classification.
    {"pde_hyperbolic", "Hyperbolic PDE"},
    {"pde_elliptic", "Elliptic PDE"},
    {"pde_parabolic", "Parabolic PDE"},
    {"heat", "Heat equation"},
    {"wave", "Wave equation"},
    {"laplace", "Laplace transform"},
    {"laplace_pde", "Laplace equation"},
    {"inverse_laplace", "Inverse Laplace transform"},
    {"fourier_series", "Fourier series"},
    // Numerical ODE methods and applied models.
    {"euler", "Euler method"},
    {"heun", "Improved Euler (Heun)"},
    {"rk4", "Runge-Kutta (RK4)"},
    {"growth_decay", "Exponential growth or decay"},
    {"cooling", "Newton's law of cooling"},
    {"logistic", "Logistic growth"},
    {"mixing", "Mixing problem"},
    {"spring_mass", "Spring-mass system"},
    {"circuit", "Electrical circuit"},
    {"falling_body", "Falling body with linear drag"},
};

const TypeName* findTypeName(const std::string& id);

struct InitialCondition {
    int order = 0;
    std::string pointText;
    std::string valueText;
    Ex point;
    Ex value;
};

std::vector<std::string> splitTopLevelCommas(const std::string& s);

bool parseInitialCondition(const std::string& raw, const std::string& y,
                           InitialCondition& ic);

std::vector<std::string> constantNames(const Ex& e);

bool explicitInitialConditionsHold(const Ex& y,
                                   const std::vector<InitialCondition>& ics,
                                   const std::string& x);

bool applyInitialConditions(Result& base, const std::vector<InitialCondition>& ics,
                            const std::string& x, const std::string& y, Ex& solOut,
                            Ex& explicitOut, bool& isExplicitOut);

bool tryNumericIVP(Builder& b, const std::string& equation,
                   const std::vector<InitialCondition>& ics);

Ex determinant(std::vector<std::vector<Ex>> m);

// Symbolic roots of a linear or quadratic family equation; defined below.
std::vector<Ex> quadraticBranches(const Ex& F, const std::string& var);

std::vector<Ex> quadraticBranches(const Ex& F, const std::string& var);

Ex tanDegrees(double angleDeg);

Ex trajectorySlopeFrom(const Ex& familySlope, double angleDeg, bool orthogonal,
                              bool& vertical);

Result solveTrajectory(const std::string& input, const std::string& c,
                              double angleDeg, const std::string& x,
                              const std::string& y, const std::string& lang,
                              bool orthogonal);

} // namespace ode_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
