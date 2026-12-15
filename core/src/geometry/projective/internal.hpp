// Infinit Lab — projective and 2D geometry workbenches: declarations shared inside the geometry_proj domain.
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
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

using Vec2 = geom::Vec2Ex;

std::vector<Ex> parseNumbers(const std::string& raw, const std::string& key);

std::vector<Vec2> parsePoints(const std::string& raw, const std::string& key);

Vec2 parsePoint(const TopicRequest& req, const std::string& key,
                const std::string& fallback);

std::array<std::array<Ex, 3>, 3> parseMatrix3(const std::string& raw,
                                              const std::string& key);

std::string mat3Text(const std::array<std::array<Ex, 3>, 3>& m);

Ex detEx(std::vector<std::vector<Ex>> m);

std::array<std::array<Ex, 3>, 3> inverse3(
    const std::array<std::array<Ex, 3>, 3>& m, const Ex& det);

bool solveLinearSystem(std::vector<std::vector<Ex>> a, std::vector<Ex> b,
                       std::vector<Ex>* x);

bool homographyFromCorrespondences(const std::vector<Vec2>& src,
                                   const std::vector<Vec2>& dst,
                                   std::array<std::array<Ex, 3>, 3>* h);

bool matrixIsIdentity(const std::array<std::array<Ex, 3>, 3>& a,
                      const std::array<std::array<Ex, 3>, 3>& b);

std::array<Ex, 3> apply3(const std::array<std::array<Ex, 3>, 3>& m,
                         const std::array<Ex, 3>& v);

Ex crossRatio(const std::vector<Vec2>& p);

bool collinear(const std::vector<Vec2>& p);

Result geomProjective2dTopicImpl(const TopicRequest& req);

Result geomBarycentricTopicImpl(const TopicRequest& req);

std::vector<Ex> trimPoly(std::vector<Ex> p);

std::vector<Ex> polyRemainder(const std::vector<Ex>& a,
                              const std::vector<Ex>& b);

std::vector<Ex> polyGcd(std::vector<Ex> a, std::vector<Ex> b);

bool numericPoly(const std::vector<Ex>& p);

std::vector<std::vector<Ex>> sylvesterMatrix(const std::vector<Ex>& p,
                                             const std::vector<Ex>& q);

Ex polyToExpr(const std::vector<Ex>& p, const std::string& var);

std::string polyText(const std::vector<Ex>& p, const std::string& var);

Result geomResultantElimTopicImpl(const TopicRequest& req);

long long binomial(int n, int k);

Ex bernstein(int n, int i, const Ex& t);

Vec2 bezierPoint(const std::vector<Vec2>& points, const Ex& t);

std::vector<Vec2> bezierDerivativeControl(const std::vector<Vec2>& points);

Vec2 bezierDerivative(const std::vector<Vec2>& points, const Ex& t);

Vec2 bezierSecondDerivative(const std::vector<Vec2>& points, const Ex& t);

Ex signedCurvature(const Vec2& d, const Vec2& dd, bool* ok);

std::pair<std::vector<Vec2>, std::vector<Vec2>> deCasteljauSplit(
    const std::vector<Vec2>& points, const Ex& t);

double bezierSpeed(const std::vector<Vec2>& derivative, double t);

double simpson(const std::vector<Vec2>& derivative, double a, double b,
               double eps, int depth);

double bezierLength(const std::vector<Vec2>& points, bool* ok);

// ------------------------------------------------------------- B-splines
//
// A B-spline is evaluated in homogeneous coordinates (w x, w y, w), so a
// NURBS curve reuses the de Boor code of a polynomial one and the Euclidean
// point is the homogeneous point divided by its weight.  Knots, weights and
// parameters are exact rationals, so every reported value stays exact.
struct BsplineCurve {
    std::vector<Rational> knots;
    std::vector<Ex> x, y, w;
};

std::string bsplineTrim(const std::string& text);

std::vector<Rational> parseRationalNumbers(const std::string& raw,
                                           const std::string& key);

std::string rationalListText(const std::vector<Rational>& values);

std::vector<Rational> clampedKnots(int n, int p);

int bsplineSpan(const std::vector<Rational>& knots, int p, int n,
                const Rational& t);

Rational bsplineBasis(const std::vector<Rational>& knots, int p, int i,
                      const Rational& t);

Ex deBoorCoordinate(const std::vector<Ex>& control,
                    const std::vector<Rational>& knots, int p, int n,
                    const Rational& t);

std::array<Ex, 3> bsplineHomogeneous(const BsplineCurve& curve, int p,
                                     const Rational& t);

Vec2 bsplinePoint(const std::array<Ex, 3>& homogeneous);

std::vector<Ex> bsplineDerivativeControl(const std::vector<Ex>& control,
                                         const std::vector<Rational>& knots,
                                         int p);

std::vector<Rational> innerKnots(const std::vector<Rational>& knots);

BsplineCurve insertKnot(const BsplineCurve& curve, int p, const Rational& u);

BsplineCurve bezierSegment(const BsplineCurve& curve, int p,
                           const Rational& t);

BsplineCurve elevateBezier(const BsplineCurve& segment, int p);

Ex bezierCoordinate(const std::vector<Ex>& control, int p,
                    const Rational& s);

std::string controlText(const BsplineCurve& curve);

std::string weightText(const BsplineCurve& curve);

void addBasisSamples(Result& r, const BsplineCurve& curve, int p);

Result geomBsplineTopic(const TopicRequest& req,
                        const std::vector<Vec2>& points);

Result geomBezierSplineTopicImpl(const TopicRequest& req);

// ---------------------------------------------------------------- Voronoi
struct Site {
    Ex x, y;
};

struct Triangle {
    int a = 0, b = 0, c = 0;
};

Ex orient2d(const Site& a, const Site& b, const Site& c);

int signOf(const Ex& e);

Ex incircle(const Site& a, const Site& b, const Site& c, const Site& d);

bool circumcenter(const Site& a, const Site& b, const Site& c, Vec2* out);

std::string siteText(const std::vector<Site>& sites);

std::string triangleText(const std::vector<Triangle>& tris);

Result geomVoronoiDelaunayTopicImpl(const TopicRequest& req);

Ex polygonSignedTwice(const std::vector<Vec2>& poly);

Ex polygonArea(const std::vector<Vec2>& poly);

Ex polygonPerimeter(const std::vector<Vec2>& poly);

bool samePoint(const Vec2& a, const Vec2& b);

Ex orient2d(const Vec2& a, const Vec2& b, const Vec2& c);

bool orientCounterClockwise(std::vector<Vec2>* poly);

bool convexPolygon(const std::vector<Vec2>& poly);

bool onSegment(const Vec2& a, const Vec2& b, const Vec2& p);

bool segmentsCross(const Vec2& a, const Vec2& b, const Vec2& c,
                   const Vec2& d);

bool isSimple(const std::vector<Vec2>& poly);

bool insideHalfPlane(const Vec2& a, const Vec2& b, const Vec2& p);

Vec2 edgeIntersection(const Vec2& s, const Vec2& e, const Vec2& a,
                      const Vec2& b);

void dropRepeatedVertices(std::vector<Vec2>* poly);

std::vector<Vec2> clipPolygon(const std::vector<Vec2>& subject,
                              const std::vector<Vec2>& window);

bool pointOnOrInside(const Vec2& p, const std::vector<Vec2>& poly);

Result geomPolygonClipTopicImpl(const TopicRequest& req);

Ex hullPerimeter(const std::vector<Vec2>& hull);

bool pointInHull(const Vec2& p, const std::vector<Vec2>& hull);

struct HullComputation {
    std::vector<Vec2> hull;
    bool duplicates = false;
    bool ok = true;
};

HullComputation buildHull(const std::vector<Vec2>& points);

Result geomConvexHullTopicImpl(const TopicRequest& req);

// ------------------------------------------------------ mesh simplification
struct Vec3d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

using Face3 = std::array<int, 3>;

Vec3d sub3(const Vec3d& a, const Vec3d& b);

Vec3d cross3(const Vec3d& a, const Vec3d& b);

double dot3(const Vec3d& a, const Vec3d& b);

double norm3(const Vec3d& v);

struct MeshTopology {
    bool closed = true;
    bool consistent = true;
    bool degenerate = false;
    std::string code;
};

MeshTopology checkMeshTopology(const std::vector<Vec3d>& verts,
                               const std::vector<Face3>& faces,
                               double areaEps);

double meshVolume(const std::vector<Vec3d>& verts,
                  const std::vector<Face3>& faces);

struct Quadric {
    std::array<double, 10> q{};
};

Quadric planeQuadric(const Vec3d& a, const Vec3d& b, const Vec3d& c);

void addQuadric(Quadric* a, const Quadric& b);

double quadricError(const Quadric& q, const Vec3d& v);

bool optimalPosition(const Quadric& q, Vec3d* out);

bool faceContains(const Face3& f, int v);

bool validCollapse(int i, int j, const Vec3d& pos,
                   const std::vector<Vec3d>& verts,
                   const std::vector<Face3>& faces,
                   const std::vector<bool>& alive, double areaEps);

Result geomMeshSimplifyTopicImpl(const TopicRequest& req);

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
