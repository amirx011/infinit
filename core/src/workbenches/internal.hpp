// infinit — calculus workbench topics: declarations shared inside the topics domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "workbenches/topics.hpp"

#include "geometry/geometry.hpp"

#include "differential_equations/ode/series_solutions.hpp"
#include "differential_equations/ode/linear_systems.hpp"
#include "algebra/linear_algebra/linalg.hpp"
#include "differential_equations/dynamical_systems/dynamical_systems.hpp"
#include "differential_equations/boundary_value/bvp.hpp"
#include "differential_equations/boundary_value/special_series.hpp"
#include "differential_equations/pde/pde_series.hpp"
#include "differential_equations/pde/pde_advanced.hpp"
#include "analysis/calculus/calculus_topics.hpp"
#include "workbenches/discrete_probability/topics_discrete.hpp"

#include "analysis/calculus/calculus_ext.hpp"
#include "foundation/expression/expr.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/expression/poly.hpp"
#include "foundation/presentation/topic_common.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

std::string numStr(double v, int digits = 6);

std::string rawNumStr(double v, int digits = 6);

Ex piMultiple(int n, double L);

Ex numOrPi(double v);

Ex smartNum(double v);

Ex exactCoeff(double v);

Ex expEx(const Ex& a);

Ex sinEx(const Ex& a);

Ex cosEx(const Ex& a);

Ex sinhEx(const Ex& a);

Ex coshEx(const Ex& a);

double evalF(const Ex& f, const std::string& x, double xv, const std::string& y = "",
             double yv = 0.0, bool* ok = nullptr);

void baseId(Result& r, const std::string& mode, const std::string& typeId,
            const std::string& variable = "");

void failFrom(Result& r, const std::exception& e, const char* where);

void failDomain(Result& r, bool en, const DomainIssue& issue);

bool validCoefficient(double v);

Ex linearCombine(double c1, const Ex& f1, double c2, const Ex& f2);

bool valueAtTime(const Ex& e, double t, double& out);

Result growthDecay(const TopicRequest& req, bool en);

Result newtonCooling(const TopicRequest& req, bool en);

Result logistic(const TopicRequest& req, bool en);

Result mixing(const TopicRequest& req, bool en);

// ---------------------------------------------------------------- spring/circuit
struct Oscillator {
    double m = 1, c = 0, k = 1, f0 = 0, w = 1, y0 = 1, v0 = 0;
    double r1 = 0, r2 = 0, alpha = 0, beta = 0;
    double a = 0, b = 0;       // particular coefficients
    double c1 = 0, c2 = 0;     // homogeneous constants
    bool resonance = false;
    bool quadratic = false;    // constant forcing with no spring and no damping
    bool linear = false;       // constant forcing with no spring but damping
    int kind = 0;              // 0 distinct real, 1 repeated, 2 complex
};

Oscillator solveOscillator(const TopicRequest& req);

Ex oscillatorSolution(const Oscillator& o, bool circuit, bool en);

Result oscillator(const TopicRequest& req, bool en, bool circuit);

Result fallingBody(const TopicRequest& req, bool en);

// Phase 6 geometric and applied modelling workbenches.
Result polarOrthogonalTopic(const TopicRequest& req, bool en);
Result isoclinesWorkbenchTopic(const TopicRequest& req, bool en);
Result odeFamilyTopicPublic(const TopicRequest& req, bool en);
Result classicCurveTopicPublic(const TopicRequest& req, bool en);
Result quadraticDragTopic(const TopicRequest& req, bool en);
Result nonlinearPendulumTopic(const TopicRequest& req, bool en);
Result logisticHarvestingTopic(const TopicRequest& req, bool en,
                               bool alleeDefault);
Result epidemicTopic(const TopicRequest& req, bool en, bool seirDefault);
Result coupledOscillatorsTopic(const TopicRequest& req, bool en);
Result multiTankMixingTopic(const TopicRequest& req, bool en);
Result torricelliTopicPublic(const TopicRequest& req, bool en);

// ---------------------------------------------------------------- numerical ODE
enum class NumMethod { Euler, Heun, Rk4 };

Result numericalOde(const TopicRequest& req, bool en, NumMethod method);

Result numericOdeTopic(const TopicRequest& req, bool en);
Result numericOdeSystemTopic(const TopicRequest& req, bool en);
Result numericOdeComplexTopic(const TopicRequest& req, bool en);
Result numericDaeTopic(const TopicRequest& req, bool en);
Result ddeTopic(const TopicRequest& req, bool en);

bool marchMethod(const Ex& f, double x0, double y0, double h, int n,
                        NumMethod method, double& finalY);

Result multistep(const TopicRequest& req, bool en);

Result errorConvergence(const TopicRequest& req, bool en);

Result linearSystem(const TopicRequest& req, bool en);

// ---------------------------------------------------------------- matrix & eigenvalues
using QMat = std::vector<std::vector<Rational>>;

std::string replaceAllText(std::string s, const std::string& from, const std::string& to);

bool parseRationalEntry(const std::string& raw, Rational& out);

bool parseMatrixText(const std::string& text, QMat& A, std::string& code);

QMat identityMatrix(int n);

QMat multiplyMatrices(const QMat& A, const QMat& B);

Rational matrixTrace(const QMat& A);

Rational matrixDeterminant(QMat M);

bool invertMatrix(const QMat& A, QMat& inverse);

Poly characteristicPolynomial(const QMat& A);

std::string rationalText(const Rational& q);

std::string polynomialText(const Poly& p, const std::string& variable);

std::string matrixText(const QMat& A);

struct EigenRoot {
    Ex value;
    double re = 0.0;
    double im = 0.0;
    int mult = 1;
    bool cplx = false;
    bool exact = true;
    bool rational = false;
    Rational q;
};

Ex numericComplexEx(double re, double im);

std::vector<std::complex<double>> durandKernerRoots(const Poly& p);

std::vector<EigenRoot> numericEigenRoots(const Poly& p);

bool exactEigenRoots(const Poly& ch, std::vector<EigenRoot>& roots);

std::vector<EigenRoot> eigenvalueRoots(const Poly& ch);

void sortEigenRoots(std::vector<EigenRoot>& roots);

std::vector<Rational> normalizeVector(std::vector<Rational> v);

std::vector<std::vector<Rational>> rationalNullspace(QMat B);

std::string complexNumberText(const std::complex<double>& z);

std::vector<std::vector<std::complex<double>>> complexNullspace(
    std::vector<std::vector<std::complex<double>>> B);

std::string vectorText(const std::vector<Rational>& v);

std::string vectorText(const std::vector<std::complex<double>>& v);

struct Eigenspace {
    EigenRoot root;
    int algebraic = 0;
    std::vector<std::vector<Rational>> qvectors;
    std::vector<std::vector<std::complex<double>>> cvectors;
    int geometric = 0;
};

std::vector<Eigenspace> buildEigenspaces(const QMat& A, const std::vector<EigenRoot>& roots);

std::complex<double> evaluateComplexPoly(const Poly& p, const std::complex<double>& z);

Result matrixEigen(const TopicRequest& req, bool en);

// ---------------------------------------------------------------- phase portrait
struct LinearPortrait {
    double tr = 0.0, det = 0.0, disc = 0.0;
    double l1re = 0.0, l1im = 0.0, l2re = 0.0, l2im = 0.0;
    std::string code;
};

LinearPortrait classifyLinearPortrait(double a, double b, double c, double d);

std::string portraitName(const std::string& code);

std::string portraitFamily(const std::string& code);

std::string linearFormText(double u, double v);

std::string eigenPairText(const LinearPortrait& p);

Result phasePortrait(const TopicRequest& req, bool en);

// ---------------------------------------------------------------- critical points
struct PlanarPoint {
    double x = 0.0, y = 0.0;
    LinearPortrait portrait;
};

bool evalBivariate(const Ex& f, double x, double y, double& out);

bool newtonCritical(const Ex& f, const Ex& g, const Ex& fx, const Ex& fy,
                    const Ex& gx, const Ex& gy, double startX, double startY,
                    double xmin, double xmax, double ymin, double ymax,
                    PlanarPoint& found);

std::string criticalNoteKey(const std::string& code);

Result criticalPoints(const TopicRequest& req, bool en);

Result predatorPrey(const TopicRequest& req, bool en);

double simpson(const Ex& f, const std::string& x, double a, double b, int intervals = 2000);

Result fourierSeries(const TopicRequest& req, bool en);

void addSineBoundaryCheck(Result& r, double L);

Result heatEquation(const TopicRequest& req, bool en);

Result waveEquation(const TopicRequest& req, bool en);

Result laplacePde(const TopicRequest& req, bool en);

// ---------------------------------------------------------------- transforms
bool splitRationalParts(const Ex& e, Ex& num, Ex& den);

Ex expandPhaseShift(const Ex& e);

// A product or power of sines and cosines is a sum of first harmonics, and
// Laplace is linear, so rewriting first turns sin^2 t into 1/2 - cos(2t)/2
// before the table is consulted.  Only pure multiples a·t are accepted; a
// shifted argument would need the time-shift theorem.
struct TrigMonomial {
    Ex coef = Num(1);
    std::vector<std::pair<std::string, Rational>> factors;
};

bool trigRate(const Ex& arg, const std::string& t, Rational& rate);

bool collectTrigMonomials(const Ex& f, const std::string& t,
                          std::vector<TrigMonomial>& out);

Ex trigFactorExpr(const std::string& name, const Rational& rate, const std::string& t);

bool splitTrigProduct(const Ex& f, const std::string& t, Ex& other, Ex& trig,
                      size_t& trigCount);

bool expandTrigPowers(const Ex& f, const std::string& t, Ex& out);

Ex laplaceOf(const Ex& f, const std::string& t, std::string& rule, bool& ok);

bool laplaceSampleMatches(const Ex& f, const Ex& F, double& sOut, double& gotOut,
                          double& wantOut);

Result laplaceTransform(const TopicRequest& req, bool en);

Result inverseLaplace(const TopicRequest& req, bool en);

// ---------------------------------------------------------------- convolution
bool parseProfile(Result& r, const std::string& input, Ex& out, const char* where);

bool containsIntegralNode(const Ex& e);

double midpointIntegral(const Ex& f, const std::string& x, double a, double b, int n,
                        const std::map<std::string, double>& fixed = {});

std::string complexStr(double re, double im);

Result convolution(const TopicRequest& req, bool en);

bool splitRationalParts(const Ex& e, Ex& num, Ex& den);

bool polynomialCoefficients(const Ex& e, const std::string& s,
                            std::map<long long, Ex>& out);

Ex extractDenominatorContent(Ex& den, const std::string& s);

Ex inverseLaplaceWithConstants(const Ex& num, const Ex& den, const std::string& s,
                               const std::string& t);

Ex delayedCopy(const Ex& e, double shift);

Result transformDerivatives(const TopicRequest& req, bool en);

Result laplaceIvp(const TopicRequest& req, bool en);

Result stepFunctions(const TopicRequest& req, bool en);

Ex expandPhaseShift(const Ex& e);

Result discontinuousForcing(const TopicRequest& req, bool en);

Result impulse(const TopicRequest& req, bool en);

bool fourierWindow(const Ex& f, double w, double T, double& re, double& im);

Result fourierTransform(const TopicRequest& req, bool en);

std::vector<double> parseList(const std::string& text);

std::vector<std::complex<double>> polynomialRoots(const std::vector<double>& coeffs);

struct BasisEntry {
    int kind = 0;          // 0 real, 1 cosine, 2 sine
    double alpha = 0;
    double beta = 0;
    int power = 0;
};

Ex basisExpr(const BasisEntry& e);

double basisDerivativeAtZero(const BasisEntry& e, int k);

bool solveLinearSystem(std::vector<std::vector<double>> M, std::vector<double> rhs,
                       std::vector<double>& out);

Result odeLinear(const TopicRequest& req, bool en);

Result odeStiff(const TopicRequest& req, bool en);

bool parseProfile(Result& r, const std::string& input, Ex& out, const char* where);

struct ResidualReport {
    double worst = 0.0;
    int samples = 0;
};

ResidualReport sampleResidual(const Ex& residual);

double initialCurveError(const Ex& solution, const Ex& profile);

std::string linearEquation(const std::vector<std::pair<double, std::string>>& terms,
                           const std::string& rhs);

Result firstOrderPde(const TopicRequest& req, bool en);

Result characteristicsPde(const TopicRequest& req, bool en);

Result classifyPde(const TopicRequest& req, bool en);

Result separationPde(const TopicRequest& req, bool en);

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
