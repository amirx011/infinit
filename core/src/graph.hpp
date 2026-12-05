// Infinit Lab — numeric graph sampling, domain/range scans and direction fields.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <map>
#include <string>
#include <vector>

namespace ode {

struct SampleOutput {
    bool ok = false;
    std::string error;
    std::vector<double> xs;
    std::vector<double> ys; // NaN marks an undefined sample
};

// Evaluates `input` on a uniform grid. Constants (for example the C in a
// solution family) are substituted before sampling.
SampleOutput sampleFunction(const std::string& input, const std::string& x, double xmin,
                            double xmax, int count,
                            const std::map<std::string, double>& constants = {});

struct Interval {
    double lo = 0;
    double hi = 0;
    bool loInfinite = false;
    bool hiInfinite = false;
    bool loOpen = true;
    bool hiOpen = true;
};

struct DomainOutput {
    bool ok = false;
    std::string error;
    std::vector<Interval> domain;
    std::vector<Interval> range;
    std::vector<double> holes;
    std::vector<double> asymptotes;
    std::vector<double> rangeHoles;
    std::vector<double> xs;
    std::vector<double> ys;
    bool rangeUnboundedBelow = false;
    bool rangeUnboundedAbove = false;
    bool splitAtZero = false;
    // Short machine-readable classification of the expression, e.g. "rational".
    std::string kind;
};

// A numeric scan of the natural domain and range over [xmin, xmax]. The result
// is honest about being sampled: the client labels it as a numeric estimate.
DomainOutput analyseDomain(const std::string& input, const std::string& x, double xmin,
                           double xmax, int samples);

struct FieldCurve {
    bool ok = false;
    double icX = 0;
    double icY = 0;
    std::vector<double> xs;
    std::vector<double> ys;
};

struct FieldOutput {
    bool ok = false;
    std::string error;
    std::string rhs;
    double xmin = -6;
    double xmax = 6;
    double ymin = -6;
    double ymax = 6;
    int cols = 0;
    int rows = 0;
    std::vector<double> slopes; // row-major; NaN marks a singular point
    std::vector<FieldCurve> curves;
};

// Direction field for a first-order equation y' = f(x, y), together with RK4
// trajectories through the supplied (or automatically chosen) initial points.
FieldOutput analyseField(const std::string& input, const std::string& x, const std::string& y,
                         double xmin, double xmax, double ymin, double ymax, int cols,
                         int rows, int curveCount, const std::vector<std::pair<double, double>>& ics);

struct TrajectorySeed {
    double x0 = 0;
    double y0 = 0;
    double v0 = 0; // y'(x0)
};

struct TrajectoryOutput {
    bool ok = false;
    std::string error;
    std::string rhs; // isolated highest derivative
    int order = 2;
    double xmin = -6;
    double xmax = 6;
    std::vector<FieldCurve> curves;
};

// Numeric trajectories for an equation y^(n) = f(x, y, y', ...). The equation
// is reduced to a first-order system and integrated with RK4 in both directions
// from every seed. This is the honest fallback when no closed form is available,
// and it also draws the solution family for higher-order equations whose exact
// answer is implicit. Orders 2 to 6 are supported.
TrajectoryOutput analyseTrajectory(const std::string& input, const std::string& x,
                                   const std::string& y, double xmin, double xmax,
                                   int curveCount,
                                   const std::vector<TrajectorySeed>& seeds);

struct SurfaceOutput {
    bool ok = false;
    std::string error;
    double xmin = -4;
    double xmax = 4;
    double ymin = -4;
    double ymax = 4;
    int nx = 0;
    int ny = 0;
    std::vector<double> zs; // row-major; NaN marks an undefined sample
};

// A triangle mesh of the zero set F(x, y, z) = 0 over a bounded box.  Vertices
// and normals are flat xyz triples; `indices` holds triangle corners.  The
// mesh is a numeric sample, so it is capped instead of growing without bound.
struct Implicit3DMeshOutput {
    bool ok = false;
    std::string error;
    double xmin = -4, xmax = 4, ymin = -4, ymax = 4, zmin = -4, zmax = 4;
    int nx = 0, ny = 0, nz = 0;
    std::vector<double> vertices; // flat [x0, y0, z0, ...]
    std::vector<double> normals;  // flat [nx0, ny0, nz0, ...]
    std::vector<int> indices;     // triangle indices
    bool capped = false;          // the triangle cap was reached
};

// Samples F on an (nx+1) x (ny+1) x (nz+1) grid and extracts the zero set with
// marching tetrahedra.  `resolution` is clamped to [8, 48]; `maxTriangles`
// bounds the output so the UI keeps its frame budget.
Implicit3DMeshOutput buildImplicit3DMesh(const std::string& input, const std::string& x,
                                         const std::string& y, const std::string& z,
                                         double xmin, double xmax, double ymin, double ymax,
                                         double zmin, double zmax, int resolution,
                                         int maxTriangles = 24000);

// ---------------------------------------------------------------- 3D curves

// One sampled parametric curve.  `xs`, `ys`, `zs` and `ts` share an index;
// a non-finite sample is stored as NaN so the painter breaks the polyline
// instead of drawing a line through a pole.
struct Curve3DSeries {
    std::string role = "primary";
    bool numericOnly = true;
    std::vector<double> ts;
    std::vector<double> xs;
    std::vector<double> ys;
    std::vector<double> zs;
};

struct Curve3DOutput {
    bool ok = false;
    std::string error;
    double xmin = -5, xmax = 5, ymin = -5, ymax = 5, zmin = -5, zmax = 5;
    std::vector<Curve3DSeries> curves;
};

// Samples (x(t), y(t), z(t)) on a uniform grid.  `samples` is the number of
// points and is clamped to [16, 2000]; the bounds are the finite samples with
// a five-percent margin (a degenerate axis gets half a unit).
Curve3DOutput buildCurve3D(const std::string& xExpr, const std::string& yExpr,
                           const std::string& zExpr, const std::string& var,
                           double t0, double t1, int samples);

// ------------------------------------------------------- 3D parametric surfaces

// A triangulated parametric surface P(u, v) = (x, y, z).  Vertices are stored
// row-major, `(nu + 1) * (nv + 1)` of them; undefined grid points are NaN and
// every quad that touches one is skipped.  Normals are unit vectors from the
// finite-difference partials, with pole vertices borrowing a neighbour.
struct ParamSurface3DOutput {
    bool ok = false;
    std::string error;
    double xmin = -4, xmax = 4, ymin = -4, ymax = 4, zmin = -4, zmax = 4;
    int nu = 0;
    int nv = 0;
    bool uClosed = false;
    bool vClosed = false;
    std::vector<double> vertices; // flat [x0, y0, z0, ...]
    std::vector<double> normals;  // flat, same length as vertices
    std::vector<int> indices;     // triangle corners
    // Numeric Gaussian and mean curvature per vertex, filled only when asked
    // for.  They are finite differences of the same parametrization, so they
    // are a numeric presentation and never claim a closed form.  Undefined
    // grid points stay NaN.
    std::vector<double> gaussianCurvature;
    std::vector<double> meanCurvature;
    bool curvatureNumeric = false;
};

// Samples P(u, v) on an (nu+1) x (nv+1) grid.  Both counts are clamped to
// [4, 96]; an empty window, an unknown symbol or a surface with no finite quad
// is refused instead of being drawn as an empty picture.  With `curvature` set
// the output also carries the numeric K/H arrays for a heat map.
ParamSurface3DOutput buildParamSurface3D(
    const std::string& xExpr, const std::string& yExpr, const std::string& zExpr,
    const std::string& u, const std::string& v, double u0, double u1, double v0,
    double v1, int nu, int nv, bool curvature = false);

// Samples z = f(x, y) on a rectangular grid for a contour/heat map.
SurfaceOutput sampleSurface(const std::string& input, const std::string& x,
                            const std::string& y, double xmin, double xmax, double ymin,
                            double ymax, int nx, int ny);

// ---------------------------------------------------------------- geometry 2D

// One drawable primitive in a 2D geometry scene.  A line is stored by its
// coefficients (a x + b y + c = 0) so the painter can clip it to the viewport;
// points and segments carry their coordinates, and a circle carries its centre
// (x, y) and radius r.  `role` is a stable tag the UI uses for colour and
// labels ("l1", "l2", "p", "q", "f", "r", "qf", ...).
struct GeomPrim2D {
    enum class Kind { Line, Point, Segment, Circle };
    Kind kind = Kind::Point;
    double x = 0;
    double y = 0;
    double x2 = 0;
    double y2 = 0;
    double a = 0;
    double b = 0;
    double c = 0;
    double r = 0;
    std::string role;
    bool dashed = false;
};

struct GeomScene2DOutput {
    bool ok = false;
    std::string error;
    double xmin = -10;
    double xmax = 10;
    double ymin = -10;
    double ymax = 10;
    std::vector<GeomPrim2D> prims;
};

// Builds the drawing for the two-line workbench from the same exact text the
// topic receives.  The scene is numeric by nature; the symbolic answer stays
// in the topic result.
GeomScene2DOutput buildGeomScene2D(const std::map<std::string, std::string>& values);

} // namespace ode
