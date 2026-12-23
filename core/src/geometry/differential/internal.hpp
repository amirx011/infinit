// infinit — surface geometry workbenches: declarations shared inside the geometry_surf domain.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "geometry/geometry.hpp"

#include "geometry/geom_common.hpp"
#include "geometry/geom_math.hpp"
#include "foundation/numeric/numeric.hpp"
#include "foundation/model/solver.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_surf_detail {

const char* const kU = "u";

const char* const kV = "v";

Ex U();

Ex V();

Ex atPoint(const Ex& e, const Ex& u0, const Ex& v0);

double realAt(const Ex& e, double u, double v, bool* ok);

// A symbolic surface expression compiled once for a quadrature grid or an
// integration loop.  Only the two surface parameters may occur as free
// variables; `pi` is a built-in constant in the numeric compiler.
struct CompiledUV {
    RealProgram program;
    bool ok = false;

    bool compile(const Ex& e) {
        program = compileReal(e);
        ok = program.ok;
        for (const auto& entry : program.vars) {
            if (entry.first != kU && entry.first != kV) ok = false;
        }
        return ok;
    }

    double eval(double u, double v, bool* valid) const {
        std::vector<double> values(program.vars.size(), 0.0);
        const auto iu = program.vars.find(kU);
        if (iu != program.vars.end()) values[iu->second] = u;
        const auto iv = program.vars.find(kV);
        if (iv != program.vars.end()) values[iv->second] = v;
        const double value = program.eval(values.data());
        if (valid) *valid = std::isfinite(value);
        return value;
    }
};

// The same idea for a curve parameter t.
struct CompiledT {
    RealProgram program;
    bool ok = false;

    bool compile(const Ex& e) {
        program = compileReal(e);
        ok = program.ok;
        for (const auto& entry : program.vars) {
            if (entry.first != "t") ok = false;
        }
        return ok;
    }

    double eval(double t, bool* valid) const {
        std::vector<double> values(program.vars.size(), 0.0);
        const auto it = program.vars.find("t");
        if (it != program.vars.end()) values[it->second] = t;
        const double value = program.eval(values.data());
        if (valid) *valid = std::isfinite(value);
        return value;
    }
};

bool simpson2d(const CompiledUV& f, double u1, double u2, double v1,
               double v2, int n, double* out);

bool gaussLegendre2d(const CompiledUV& f, double u1, double u2, double v1,
                     double v2, int n, double* out);

Ex parseSurfaceExpr(const TopicRequest& req, const char* key,
                    const char* fallback, bool* ok);

Ex parseCurveExpr(const TopicRequest& req, const char* key,
                  const char* fallback, bool* ok, bool* foreignSymbol);

struct Surface {
    Ex x, y, z;
    bool graph = false;
};

bool buildSurface(const TopicRequest& req, Surface* s, Result& r);

// A metric together with its first derivatives and the six Christoffel
// symbols.  Everything is symbolic in u and v.
struct Metric {
    Ex E, F, G, W;
    Ex Eu, Ev, Fu, Fv, Gu, Gv;
    // gamma[k][i][j] = Gamma^k_ij.
    Ex gamma[2][2][2];
};

void buildMetric(const Surface& s, Metric* m);

struct Local {
    Ex r[3];
    Ex ru[3], rv[3];
    Ex ruu[3], ruv[3], rvv[3];
    Ex E, F, G, W;
    Ex N[3], n[3];
    Ex e, f, g;
    // A = N . r_uu, B = N . r_uv, C = N . r_vv: the second fundamental form
    // scaled by |N|, so the curvature formulas stay free of square roots.
    Ex A, B, C;
};

bool buildLocalAt(const Surface& s, const Ex& u0, const Ex& v0, bool substitute,
                  Local* L, Result& r);

bool buildLocal(const Surface& s, const Ex& u0, const Ex& v0, Local* L,
                Result& r);

bool buildLocalSymbolic(const Surface& s, Local* L, Result& r);

Ex gaussianCurvature(const Local& L);

Ex meanCurvature(const Local& L);

struct Principal {
    Ex k1, k2;
    bool exact = false;
    double n1 = 0.0, n2 = 0.0;
};

Principal principalCurvatures(const Local& L);

// The shape operator S = I^{-1} II in the (u, v) basis.  Its eigenvectors are
// the principal directions.
struct ShapeOperator {
    Ex s00, s01, s10, s11;
};

ShapeOperator shapeOperator(const Local& L);

struct PrincipalDirections {
    Ex a1, b1, a2, b2;
    bool exact = false;
    double na1 = 0.0, nb1 = 0.0, na2 = 0.0, nb2 = 0.0;
};

PrincipalDirections principalDirections(const ShapeOperator& S,
                                        const Principal& p);

std::string curvatureType(const Local& L);

void addSurfaceSteps(Result& r, const Surface& s, const Ex& u0,
                     const Ex& v0);

void addSurfaceBaseFunctions(Result& r, const Local& L);

bool addRegularityChecks(Result& r, const Local& L);

Result geomSurfaceTangentTopicImpl(const TopicRequest& req);

Result geomFirstFundamentalTopicImpl(const TopicRequest& req);

Result geomSecondFundamentalTopicImpl(const TopicRequest& req);

Result geomSurfaceCurvatureTopicImpl(const TopicRequest& req);

Result geomSurfaceCurvesTopicImpl(const TopicRequest& req);

Result geomChristoffelTopicImpl(const TopicRequest& req);

Result geomGeodesicsTopicImpl(const TopicRequest& req);

Result geomGlobalSurfaceTopicImpl(const TopicRequest& req);

// ------------------------------------------------------ Riemannian metrics
//
// A metric is given directly by its three components g_uu, g_uv and g_vv as
// functions of the parameters u and v.  This is the intrinsic point of view:
// no ambient surface is assumed, so the Christoffel symbols, the Riemann
// tensor, the Ricci tensor, the scalar curvature and the geodesic equations
// are all built from g and its first and second derivatives alone.
enum class RiemannTask { All, Christoffel, Curvature, Geodesic };

bool riemannTaskOf(const std::string& text, RiemannTask* out);

struct RiemannMetric {
    Ex E, F, G, W;
    Ex Eu, Ev, Fu, Fv, Gu, Gv;
    // gamma[k][i][j] = Gamma^k_ij, symmetric in the two lower indices.
    Ex gamma[2][2][2];
};

bool riemannComponent(const TopicRequest& req, const char* key,
                      const char* fallback, Ex* out, Result& r);

bool buildRiemannMetric(const TopicRequest& req, RiemannMetric* m, Result& r);

Ex riemannSum(const std::vector<Ex>& terms);

Ex riemannDet3(const Ex m[3][3]);

std::string riemannPlain(const Ex& e);

double riemannNumber(const Ex& e, const Ex& u0, const Ex& v0, bool* ok);

bool riemannZeroAt(const Ex& e, const Ex& u0, const Ex& v0);

Result geomRiemannMetricTopicImpl(const TopicRequest& req);

} // namespace geometry_surf_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
