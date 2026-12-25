// infinit — linear-algebra, conic, quadric and least-squares geometry: declarations shared inside the geometry_lin domain.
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
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace ode {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

using Mat2 = std::array<std::array<Ex, 2>, 2>;

using Mat3 = std::array<std::array<Ex, 3>, 3>;

bool rationalOf(const Ex& e, Rational* out);

int ratSign(const Rational& r);

std::string ratText(const Rational& r);

Ex requireRational(const TopicRequest& req, const std::string& key,
                   const std::string& fallback);

std::vector<Ex> parseScalarList(const std::string& raw,
                                const std::string& key);

Ex listValue(const TopicRequest& req, const std::string& key,
             const std::string& fallback);

std::vector<Ex> parseCoordinateList(const TopicRequest& req,
                                    const std::string& key,
                                    const std::string& fallback);

std::string mat2Text(const Ex& a, const Ex& b, const Ex& c, const Ex& d);

std::string mat3Text(const Mat3& m);

bool numericClose(const Ex& e, double target, double tol = 1e-8);

Ex affineX(const Ex& a, const Ex& b, const Ex& tx, const Ex& x,
           const Ex& y);

Ex affineY(const Ex& c, const Ex& d, const Ex& ty, const Ex& x,
           const Ex& y);

// ------------------------------------------------------------- transform 2D
struct Transform2 {
    Ex a, b, c, d, tx, ty;
};

Result geomTransform2dTopicImpl(const TopicRequest& req);

// ------------------------------------------------------------- transform 3D
struct Transform3 {
    Mat3 m;
    Ex tx, ty, tz;
};

Mat3 identity3();

Mat3 multiply3(const Mat3& a, const Mat3& b);

Mat3 transpose3(const Mat3& a);

Ex det3Ex(const Mat3& m);

Mat3 rotationX(const Ex& angle);

Mat3 rotationY(const Ex& angle);

Mat3 rotationZ(const Ex& angle);

Mat3 axisRotation(const Ex& ax, const Ex& ay, const Ex& az, const Ex& angle);

Mat3 parseMatrix3(const std::string& raw);

std::string quaternionText(double w, double x, double y, double z);

// ------------------------------------------------------- numeric SVD (3x3)
struct Mat3d {
    double m[3][3];
};

// Unit-quaternion helpers shared by the quaternion transform kinds.
struct Quat {
    double w = 1.0, x = 0.0, y = 0.0, z = 0.0;
};

Quat quatMul(const Quat& a, const Quat& b);
Quat quatConj(const Quat& q);
double quatNorm(const Quat& q);
Quat quatNormalize(const Quat& q);
Quat quatInverse(const Quat& q);
Mat3d quatToMatrix(const Quat& q);
Quat quatRotateVector(const Quat& q, double vx, double vy, double vz);
void quatValues(const Quat& q, double out[4]);

Result geomTransform3dQuaternionKind(const TopicRequest& req,
                                     const std::string& kind);

Mat3d identity3d();

void jacobiEigen3(const Mat3d& input, double values[3], Mat3d* vectors);

std::string mat3dText(const Mat3d& m, int digits = 6);

double svd3(const Mat3d& m, double sigma[3], Mat3d* u, Mat3d* v);

Result geomTransform3dTopicImpl(const TopicRequest& req);

// ------------------------------------------------------------- conic
struct Conic {
    Rational A, B, C, D, E, F;
};

std::string conicType(const Conic& c);

Result geomConicClassifyTopicImpl(const TopicRequest& req);

// --------------------------------------------------- conic properties
//
// Foci, directrices, latus rectum, tangents from a point, the polar line and
// the reflection property of a non-degenerate conic.  The classification, the
// centre and the eigenvalue frame come from the exact machinery above; the
// metric elements (foci, directrices) are numeric because their coordinates
// are irrational in general, while the polar, the tangents and the reflection
// datum are exact whenever the input point is rational.
enum class ConicPropTask { Elements, Polar, Tangents, Reflection };

std::string conicLowerTrim(const std::string& text);

bool conicPropTaskOf(const std::string& text, ConicPropTask* out);

double conicValueAt(const Conic& c, double x, double y);

Ex conicValueEx(const Conic& c, const Ex& x, const Ex& y);

Ex conicBilinear(const Conic& c, const Ex& x0, const Ex& y0, const Ex& x,
                 const Ex& y);

struct PolarLine {
    Rational a, b, c;
};

PolarLine conicPolarOf(const Conic& k, const Rational& x0,
                       const Rational& y0);

struct ConicFrame {
    std::string type;
    bool valid = false;
    bool central = false;
    bool parabola = false;
    double a = 0.0;   // semi-major / transverse semi-axis / radius
    double b = 0.0;   // semi-minor / conjugate semi-axis
    double p = 0.0;   // parabola focal parameter, signed
    double cx = 0.0, cy = 0.0;
    double ux = 0.0, uy = 0.0; // major/transverse/axis-of-symmetry direction
    double wx = 0.0, wy = 0.0; // conjugate / directrix direction
    double vx = 0.0, vy = 0.0; // parabola vertex
    double f1x = 0.0, f1y = 0.0, f2x = 0.0, f2y = 0.0;
    double e = 0.0;
    double lr = 0.0;
    bool twoFoci = false;
    bool hasDirectrix = false;
    double dnx = 0.0, dny = 0.0, dc1 = 0.0, dc2 = 0.0;
};

double conicNorm(double x, double y);

void conicEigenvector(double A, double B, double C, double lambda, double* vx,
                      double* vy);

ConicFrame conicFrameOf(const Conic& c, const std::string& type);

double conicLineDistance(double x, double y, double a, double b, double c);

double conicChordLength(const Conic& c, double px, double py, double dx,
                        double dy);

std::string conicLineText(const Ex& a, const Ex& b, const Ex& c);

std::string conicNum(double value, int digits = 6);

std::string conicNumericLine(double a, double b, double c);

Result conicPropFailure(Result& r, const std::string& code,
                        const std::string& detail = "");

Result conicPropsElements(Result& r, const Conic& c);

Result conicPropsPolar(Result& r, const Conic& c, const ConicFrame& f,
                       const Rational& x0, const Rational& y0);

Result conicPropsTangents(Result& r, const Conic& c, const ConicFrame& f,
                          const Rational& x0, const Rational& y0);

Result conicPropsReflection(Result& r, const Conic& c, const ConicFrame& f,
                            const Rational& x0, const Rational& y0);

Result geomConicPropertiesTopicImpl(const TopicRequest& req);

// ------------------------------------------------------------- exact rational
// matrix helpers for the quadric classification.
struct RM3 {
    Rational m[3][3];
};

Rational rdet3(const RM3& A);

bool rinverse3(const RM3& A, RM3* inv);

void rmatvec(const RM3& A, const Rational v[3], Rational out[3]);

Rational rdot(const Rational a[3], const Rational b[3]);

void rcross(const Rational a[3], const Rational b[3], Rational out[3]);

int signChanges(const std::vector<Rational>& c);

void eigenSigns3(const RM3& A, int* positive, int* negative, int* zero);

Rational evalPoly(const std::vector<Rational>& c, const Rational& x);

bool exactEigen3(const RM3& A, std::vector<Ex>* out);

std::vector<double> numericEigen3d(const double m[3][3]);

std::vector<double> numericEigen3(const RM3& A);

std::string quadricClass(const RM3& A, const Rational b[3],
                         const Rational c, int positive, int negative,
                         int zero, Rational* rOut);

// ------------------------------------------------------------- quadric
struct Quadric {
    RM3 A;
    Rational b[3];
    Rational c;
};

Result geomQuadricClassifyTopicImpl(const TopicRequest& req);

Result geomQuadraticFormTopicImpl(const TopicRequest& req);

bool solveLinearExact(std::vector<std::vector<Ex>> A, std::vector<Ex> b,
                      std::vector<Ex>* x);

Result geomLeastSquaresFitTopicImpl(const TopicRequest& req);

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
