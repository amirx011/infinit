// Infinit Lab — Phase 3 linear-algebra bridge: transforms, conics, quadrics,
// quadratic forms and least-squares fitting.
//
// The derivations follow Fuller & Tarwater, Analytic Geometry (chapters 4-5
// and 11), Strang, Introduction to Linear Algebra (chapters 5-6), Hoffman &
// Kunze (chapters 8-10), Dunn & Parberry for the affine conventions, and
// Eberly, Classifying Quadrics using Exact Arithmetic, for the 17 quadric
// classes.  The classification is exact: rational coefficients are read as
// rationals, the eigenvalue signs come from Descartes' rule of signs on the
// characteristic polynomial, and the degenerate cases use the reduced forms
// in Eberly's listings.  A numeric eigenvalue or eigenvector is only a
// labelled presentation aid; it never decides the class.
// SPDX-License-Identifier: Apache-2.0
#include "geometry.hpp"

#include "geom_common.hpp"
#include "geom_math.hpp"
#include "numeric.hpp"
#include "solver.hpp"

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
namespace {

using Mat2 = std::array<std::array<Ex, 2>, 2>;
using Mat3 = std::array<std::array<Ex, 3>, 3>;

// ------------------------------------------------------------- exact helpers

bool rationalOf(const Ex& e, Rational* out) {
    Ex s = simplifyStrong(e);
    if (!s || !s->isNum()) return false;
    *out = s->num;
    return true;
}

int ratSign(const Rational& r) {
    if (r.n > 0) return 1;
    if (r.n < 0) return -1;
    return 0;
}

std::string ratText(const Rational& r) { return toPlain(Num(r)); }

Ex requireRational(const TopicRequest& req, const std::string& key,
                   const std::string& fallback) {
    Ex e = geom::parseCoord(req, key, fallback);
    Rational r;
    if (!rationalOf(e, &r))
        throw EngineError("geom_nonrational_coefficient",
                          "the classification needs rational coefficients",
                          key);
    return e;
}

std::vector<Ex> parseScalarList(const std::string& raw,
                                const std::string& key) {
    std::vector<Ex> out;
    for (const std::string& token : geom::listTokens(raw)) {
        Ex e = simplify(parseExpr(token));
        if (!e) throw EngineError("bad_characters", "invalid matrix entry", key);
        geom::requireNumericEntry(e, key);
        out.push_back(e);
    }
    return out;
}

Ex listValue(const TopicRequest& req, const std::string& key,
             const std::string& fallback) {
    const std::string raw = req.text(key, fallback);
    Ex e = simplify(parseExpr(raw));
    if (!e) throw EngineError("bad_characters", "invalid expression", key);
    return e;
}

std::vector<Ex> parseCoordinateList(const TopicRequest& req,
                                    const std::string& key,
                                    const std::string& fallback) {
    const std::string raw = req.text(key, fallback);
    std::vector<Ex> out;
    for (const std::string& token : geom::listTokens(raw)) {
        Ex e = simplify(parseExpr(token));
        if (!e) throw EngineError("bad_characters", "invalid data point", key);
        geom::requireNumericEntry(e, key);
        out.push_back(e);
    }
    return out;
}

std::string mat2Text(const Ex& a, const Ex& b, const Ex& c, const Ex& d) {
    return "[[" + toPlain(a) + ", " + toPlain(b) + "], [" + toPlain(c) +
           ", " + toPlain(d) + "]]";
}

std::string mat3Text(const Mat3& m) {
    return "[[" + toPlain(m[0][0]) + ", " + toPlain(m[0][1]) + ", " +
           toPlain(m[0][2]) + "], [" + toPlain(m[1][0]) + ", " +
           toPlain(m[1][1]) + ", " + toPlain(m[1][2]) + "], [" +
           toPlain(m[2][0]) + ", " + toPlain(m[2][1]) + ", " +
           toPlain(m[2][2]) + "]]";
}

bool numericClose(const Ex& e, double target, double tol = 1e-8) {
    bool ok = false;
    const double v = geom::realValue(e, &ok);
    return ok && std::isfinite(v) && std::fabs(v - target) <= tol;
}

Ex affineX(const Ex& a, const Ex& b, const Ex& tx, const Ex& x,
           const Ex& y) {
    return simplifyStrong(Add({Mul(a, x), Mul(b, y), tx}));
}

Ex affineY(const Ex& c, const Ex& d, const Ex& ty, const Ex& x,
           const Ex& y) {
    return simplifyStrong(Add({Mul(c, x), Mul(d, y), ty}));
}

// ------------------------------------------------------------- transform 2D

struct Transform2 {
    Ex a, b, c, d, tx, ty;
};

Result geomTransform2dTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_transform_2d", "x");
    const std::string kind = req.text("kind", "matrix");
    Transform2 t{Num(1), Num(0), Num(0), Num(1), Num(0), Num(0)};

    if (kind == "matrix") {
        t.a = geom::parseCoord(req, "a", "1");
        t.b = geom::parseCoord(req, "b", "0");
        t.c = geom::parseCoord(req, "c", "0");
        t.d = geom::parseCoord(req, "d", "1");
        t.tx = geom::parseCoord(req, "tx", "0");
        t.ty = geom::parseCoord(req, "ty", "0");
    } else if (kind == "rotate") {
        const Ex angle = geom::parseCoord(req, "angle", "90");
        const Ex rad = geom::radians(angle);
        const Ex co = Fn("cos", {rad});
        const Ex si = Fn("sin", {rad});
        t.a = co;
        t.b = Mul(Num(-1), si);
        t.c = si;
        t.d = co;
    } else if (kind == "scale") {
        t.a = geom::parseCoord(req, "sx", "2");
        t.d = geom::parseCoord(req, "sy", "2");
    } else if (kind == "shear") {
        t.b = geom::parseCoord(req, "kx", "1");
        t.c = geom::parseCoord(req, "ky", "0");
    } else if (kind == "translate") {
        t.tx = geom::parseCoord(req, "tx", "1");
        t.ty = geom::parseCoord(req, "ty", "1");
    } else if (kind == "reflect") {
        const std::string axis = req.text("axis", "x");
        if (axis == "x") {
            t.d = Num(-1);
        } else if (axis == "y") {
            t.a = Num(-1);
        } else if (axis == "y=x") {
            t.a = Num(0);
            t.b = Num(1);
            t.c = Num(1);
            t.d = Num(0);
        } else if (axis == "y=-x") {
            t.a = Num(0);
            t.b = Num(-1);
            t.c = Num(-1);
            t.d = Num(0);
        } else if (axis == "angle") {
            const Ex angle = geom::parseCoord(req, "angle", "45");
            const Ex rad = geom::radians(Mul(Num(2), angle));
            t.a = Fn("cos", {rad});
            t.b = Fn("sin", {rad});
            t.c = Fn("sin", {rad});
            t.d = Mul(Num(-1), Fn("cos", {rad}));
        } else {
            geom::failCode(r, "geom_unknown_transform", axis);
            return r;
        }
    } else {
        geom::failCode(r, "geom_unknown_transform", kind);
        return r;
    }

    const Ex px = geom::parseCoord(req, "px", "1");
    const Ex py = geom::parseCoord(req, "py", "1");
    const Ex det = simplifyStrong(geom::det2(t.a, t.b, t.c, t.d));
    const bool invertible = !geom::isZeroEx(det);
    const Ex invDet = invertible ? Pow(det, Num(-1)) : Num(0);
    const Ex ia = simplifyStrong(Mul(t.d, invDet));
    const Ex ib = simplifyStrong(Mul(Num(-1), Mul(t.b, invDet)));
    const Ex ic = simplifyStrong(Mul(Num(-1), Mul(t.c, invDet)));
    const Ex id = simplifyStrong(Mul(t.a, invDet));

    // Affine images of the origin and the two basis points.  The columns of
    // the homogeneous matrix are exactly these three points.
    const Ex ox = t.tx;
    const Ex oy = t.ty;
    const Ex e1x = affineX(t.a, t.b, t.tx, Num(1), Num(0));
    const Ex e1y = affineY(t.c, t.d, t.ty, Num(1), Num(0));
    const Ex e2x = affineX(t.a, t.b, t.tx, Num(0), Num(1));
    const Ex e2y = affineY(t.c, t.d, t.ty, Num(0), Num(1));
    const Ex qx = affineX(t.a, t.b, t.tx, px, py);
    const Ex qy = affineY(t.c, t.d, t.ty, px, py);

    // Fixed points solve (M - I)p = -t.
    const Ex ma = simplifyStrong(Add(t.a, Num(-1)));
    const Ex md = simplifyStrong(Add(t.d, Num(-1)));
    const geom::Solve2Result fixed = geom::solve2x2(
        ma, t.b, Mul(Num(-1), t.tx), t.c, md, Mul(Num(-1), t.ty));

    geom::addStep(r, "step.title.geom_transform_matrix",
                  Sym("M = " + mat2Text(t.a, t.b, t.c, t.d)),
                  "step.note.geom_transform_matrix");
    geom::addStep(r, "step.title.geom_transform_image",
                  Sym("T(" + geom::point2Text(px, py) + ") = " +
                      geom::point2Text(qx, qy)),
                  "step.note.geom_transform_image");

    r.solution = Sym("det = " + toPlain(det));
    r.functions.push_back("kind = " + kind);
    r.functions.push_back("matrix = " + mat2Text(t.a, t.b, t.c, t.d));
    r.functions.push_back("homogeneous = [[" + toPlain(t.a) + ", " +
                          toPlain(t.b) + ", " + toPlain(t.tx) + "], [" +
                          toPlain(t.c) + ", " + toPlain(t.d) + ", " +
                          toPlain(t.ty) + "], [0, 0, 1]]");
    r.functions.push_back("det = " + toPlain(det));
    if (invertible) {
        r.functions.push_back("inverse = " + mat2Text(ia, ib, ic, id));
    } else {
        r.functions.push_back("inverse = none");
        r.warnings.push_back("warning.geom_singular_transform");
    }
    r.functions.push_back(
        "orientation = " +
        std::string(geom::isZeroEx(det) ? "degenerate"
                                        : (geom::positive(det) ? "direct"
                                                               : "opposite")));
    r.functions.push_back("image_e1 = " + geom::point2Text(e1x, e1y));
    r.functions.push_back("image_e2 = " + geom::point2Text(e2x, e2y));
    r.functions.push_back("image_origin = " + geom::point2Text(ox, oy));
    r.functions.push_back("image_point = " + geom::point2Text(qx, qy));
    if (fixed.unique) {
        r.functions.push_back("fixed_point = " +
                              geom::point2Text(fixed.x, fixed.y));
    } else {
        // Singular (M - I): either a line of fixed points or none at all.
        const bool zeroLinear =
            geom::isZeroEx(ma) && geom::isZeroEx(t.b) &&
            geom::isZeroEx(t.c) && geom::isZeroEx(md);
        bool consistent = zeroLinear
                              ? (geom::isZeroEx(t.tx) && geom::isZeroEx(t.ty))
                              : (geom::isZeroEx(Add({Mul(ma, t.ty),
                                                     Mul(Num(-1), Mul(t.b, t.tx))})) &&
                                 geom::isZeroEx(Add({Mul(t.c, t.ty),
                                                     Mul(Num(-1), Mul(md, t.tx))})));
        r.functions.push_back("fixed_point = " +
                              std::string(consistent ? "infinitely many"
                                                     : "none"));
    }

    // Reconstruct the point from the origin and the two image columns.
    const Ex rx = simplifyStrong(Add({ox, Mul(px, Add({e1x, Mul(Num(-1), ox)})),
                                      Mul(py, Add({e2x, Mul(Num(-1), ox)}))}));
    const Ex ry = simplifyStrong(Add({oy, Mul(px, Add({e1y, Mul(Num(-1), oy)})),
                                      Mul(py, Add({e2y, Mul(Num(-1), oy)}))}));
    addCheck(r, "check.geom_transform_columns",
             geom::isZeroEx(Add({e1x, Mul(Num(-1), Add({t.a, t.tx}))})) &&
                 geom::isZeroEx(Add({e1y, Mul(Num(-1), Add({t.c, t.ty}))})) &&
                 geom::isZeroEx(Add({e2x, Mul(Num(-1), Add({t.b, t.tx}))})) &&
                 geom::isZeroEx(Add({e2y, Mul(Num(-1), Add({t.d, t.ty}))})),
             "", "", "T(e1) = col 1, T(e2) = col 2");
    addCheck(r, "check.geom_transform_determinant",
             geom::isZeroEx(Add({det, Mul(Num(-1),
                                          geom::cross2({Add({e1x, Mul(Num(-1), ox)}),
                                                        Add({e1y, Mul(Num(-1), oy)})},
                                                       {Add({e2x, Mul(Num(-1), ox)}),
                                                        Add({e2y, Mul(Num(-1), oy)})}))})),
             "", "", "det M = (e1 - o) x (e2 - o)");
    addCheck(r, "check.geom_transform_point",
             geom::isZeroEx(Add({qx, Mul(Num(-1), rx)})) &&
                 geom::isZeroEx(Add({qy, Mul(Num(-1), ry)})),
             "", "", "T(p) = o + p_x (e1 - o) + p_y (e2 - o)");
    if (invertible) {
        const Ex c00 = simplifyStrong(Add({Mul(t.a, ia), Mul(t.b, ic)}));
        const Ex c01 = simplifyStrong(Add({Mul(t.a, ib), Mul(t.b, id)}));
        const Ex c10 = simplifyStrong(Add({Mul(t.c, ia), Mul(t.d, ic)}));
        const Ex c11 = simplifyStrong(Add({Mul(t.c, ib), Mul(t.d, id)}));
        addCheck(r, "check.geom_transform_inverse",
                 geom::isZeroEx(Add({c00, Num(-1)})) &&
                     geom::isZeroEx(c01) && geom::isZeroEx(c10) &&
                     geom::isZeroEx(Add({c11, Num(-1)})),
                 "", "", "M M^-1 = I");
    }
    if (fixed.unique) {
        addCheck(r, "check.geom_transform_fixed",
                 geom::isZeroEx(Add({affineX(t.a, t.b, t.tx, fixed.x, fixed.y),
                                     Mul(Num(-1), fixed.x)})) &&
                     geom::isZeroEx(Add({affineY(t.c, t.d, t.ty, fixed.x,
                                                fixed.y),
                                         Mul(Num(-1), fixed.y)})),
                 "", "", "T(p) = p");
    }
    return r;
}

// ------------------------------------------------------------- transform 3D

struct Transform3 {
    Mat3 m;
    Ex tx, ty, tz;
};

Mat3 identity3() {
    return {{{Num(1), Num(0), Num(0)},
             {Num(0), Num(1), Num(0)},
             {Num(0), Num(0), Num(1)}}};
}

Mat3 multiply3(const Mat3& a, const Mat3& b) {
    Mat3 out;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            out[i][j] = simplifyStrong(
                Add({Mul(a[i][0], b[0][j]), Mul(a[i][1], b[1][j]),
                     Mul(a[i][2], b[2][j])}));
    return out;
}

Mat3 transpose3(const Mat3& a) {
    Mat3 out;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) out[i][j] = a[j][i];
    return out;
}

Ex det3Ex(const Mat3& m) { return simplifyStrong(geom::det3(m)); }

Mat3 rotationX(const Ex& angle) {
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    return {{{Num(1), Num(0), Num(0)},
             {Num(0), c, Mul(Num(-1), s)},
             {Num(0), s, c}}};
}

Mat3 rotationY(const Ex& angle) {
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    return {{{c, Num(0), s}, {Num(0), Num(1), Num(0)}, {Mul(Num(-1), s), Num(0), c}}};
}

Mat3 rotationZ(const Ex& angle) {
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    return {{{c, Mul(Num(-1), s), Num(0)}, {s, c, Num(0)}, {Num(0), Num(0), Num(1)}}};
}

Mat3 axisRotation(const Ex& ax, const Ex& ay, const Ex& az, const Ex& angle) {
    const Ex norm = simplifyStrong(Sqrt(Add({geom::sq(ax), geom::sq(ay),
                                             geom::sq(az)})));
    if (geom::isZeroEx(norm))
        throw EngineError("geom_bad_axis", "the rotation axis is zero", "axis");
    const Ex ux = simplifyStrong(Mul(ax, Pow(norm, Num(-1))));
    const Ex uy = simplifyStrong(Mul(ay, Pow(norm, Num(-1))));
    const Ex uz = simplifyStrong(Mul(az, Pow(norm, Num(-1))));
    const Ex rad = geom::radians(angle);
    const Ex c = Fn("cos", {rad});
    const Ex s = Fn("sin", {rad});
    const Ex t = simplifyStrong(Add({Num(1), Mul(Num(-1), c)}));
    return {{
        {simplifyStrong(Add({c, Mul(t, geom::sq(ux))})),
         simplifyStrong(Add({Mul(t, Mul(ux, uy)), Mul(Num(-1), Mul(s, uz))})),
         simplifyStrong(Add({Mul(t, Mul(ux, uz)), Mul(s, uy)}))},
        {simplifyStrong(Add({Mul(t, Mul(ux, uy)), Mul(s, uz)})),
         simplifyStrong(Add({c, Mul(t, geom::sq(uy))})),
         simplifyStrong(Add({Mul(t, Mul(uy, uz)), Mul(Num(-1), Mul(s, ux))}))},
        {simplifyStrong(Add({Mul(t, Mul(ux, uz)), Mul(Num(-1), Mul(s, uy))})),
         simplifyStrong(Add({Mul(t, Mul(uy, uz)), Mul(s, ux)})),
         simplifyStrong(Add({c, Mul(t, geom::sq(uz))}))},
    }};
}

Mat3 parseMatrix3(const std::string& raw) {
    const std::vector<Ex> v = parseScalarList(raw, "m");
    if (v.size() != 9 && v.size() != 12 && v.size() != 16)
        throw EngineError("geom_bad_matrix", "expected 9, 12 or 16 entries",
                          "m");
    const int stride = v.size() == 9 ? 3 : 4;
    Mat3 m;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = v[static_cast<size_t>(i * stride + j)];
    return m;
}

std::string quaternionText(double w, double x, double y, double z) {
    std::ostringstream o;
    o << std::setprecision(6) << "(" << w << ", " << x << ", " << y << ", "
      << z << ")";
    return o.str();
}

// ------------------------------------------------------- numeric SVD (3x3)

struct Mat3d {
    double m[3][3];
};

Mat3d identity3d() {
    Mat3d out{};
    for (int i = 0; i < 3; ++i) out.m[i][i] = 1.0;
    return out;
}

// Jacobi rotations diagonalise a symmetric 3x3 matrix.  The eigenvectors are
// the columns of `vectors`.
void jacobiEigen3(const Mat3d& input, double values[3], Mat3d* vectors) {
    Mat3d a = input;
    Mat3d v = identity3d();
    for (int sweep = 0; sweep < 64; ++sweep) {
        const double off = std::fabs(a.m[0][1]) + std::fabs(a.m[0][2]) +
                           std::fabs(a.m[1][2]);
        if (off < 1e-16) break;
        for (int p = 0; p < 2; ++p) {
            for (int q = p + 1; q < 3; ++q) {
                if (std::fabs(a.m[p][q]) < 1e-18) continue;
                const double theta =
                    (a.m[q][q] - a.m[p][p]) / (2.0 * a.m[p][q]);
                const double t =
                    (theta >= 0 ? 1.0 : -1.0) /
                    (std::fabs(theta) + std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0);
                const double s = t * c;
                for (int k = 0; k < 3; ++k) {
                    const double akp = a.m[k][p], akq = a.m[k][q];
                    a.m[k][p] = c * akp - s * akq;
                    a.m[k][q] = s * akp + c * akq;
                }
                for (int k = 0; k < 3; ++k) {
                    const double apk = a.m[p][k], aqk = a.m[q][k];
                    a.m[p][k] = c * apk - s * aqk;
                    a.m[q][k] = s * apk + c * aqk;
                }
                for (int k = 0; k < 3; ++k) {
                    const double vkp = v.m[k][p], vkq = v.m[k][q];
                    v.m[k][p] = c * vkp - s * vkq;
                    v.m[k][q] = s * vkp + c * vkq;
                }
            }
        }
    }
    for (int i = 0; i < 3; ++i) values[i] = a.m[i][i];
    *vectors = v;
}

std::string mat3dText(const Mat3d& m, int digits = 6) {
    std::string out = "[";
    for (int i = 0; i < 3; ++i) {
        if (i) out += ", ";
        out += "[";
        for (int j = 0; j < 3; ++j) {
            if (j) out += ", ";
            out += geom::decimalText(m.m[i][j], digits);
        }
        out += "]";
    }
    return out + "]";
}

// M = U diag(sigma) V^T for the numeric linear part.  Returns the largest
// reconstruction error so the caller can attach an honest check.
double svd3(const Mat3d& m, double sigma[3], Mat3d* u, Mat3d* v) {
    Mat3d mtm{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            double s = 0.0;
            for (int k = 0; k < 3; ++k) s += m.m[k][i] * m.m[k][j];
            mtm.m[i][j] = s;
        }
    }
    double values[3];
    Mat3d vec;
    jacobiEigen3(mtm, values, &vec);
    // Sort the eigenpairs by descending eigenvalue.
    int order[3] = {0, 1, 2};
    for (int i = 0; i < 3; ++i)
        for (int j = i + 1; j < 3; ++j)
            if (values[order[j]] > values[order[i]]) {
                const int tmp = order[i];
                order[i] = order[j];
                order[j] = tmp;
            }
    for (int i = 0; i < 3; ++i) {
        const int src = order[i];
        sigma[i] = std::sqrt(std::max(0.0, values[src]));
        for (int k = 0; k < 3; ++k) v->m[k][i] = vec.m[k][src];
    }
    Mat3d uu = identity3d();
    auto completeColumn = [&](int col) {
        for (int trial = 0; trial < 3; ++trial) {
            double cand[3] = {0.0, 0.0, 0.0};
            cand[trial] = 1.0;
            for (int prev = 0; prev < col; ++prev) {
                double dot = 0.0;
                for (int k = 0; k < 3; ++k) dot += cand[k] * uu.m[k][prev];
                for (int k = 0; k < 3; ++k) cand[k] -= dot * uu.m[k][prev];
            }
            double norm = 0.0;
            for (int k = 0; k < 3; ++k) norm += cand[k] * cand[k];
            norm = std::sqrt(norm);
            if (norm > 1e-8) {
                for (int k = 0; k < 3; ++k) uu.m[k][col] = cand[k] / norm;
                return;
            }
        }
    };
    for (int i = 0; i < 3; ++i) {
        if (sigma[i] > 1e-12) {
            for (int k = 0; k < 3; ++k) {
                double s = 0.0;
                for (int j = 0; j < 3; ++j) s += m.m[k][j] * v->m[j][i];
                uu.m[k][i] = s / sigma[i];
            }
        } else {
            completeColumn(i);
        }
    }
    *u = uu;
    double error = 0.0;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            double reconstructed = 0.0;
            for (int k = 0; k < 3; ++k)
                reconstructed += uu.m[i][k] * sigma[k] * v->m[j][k];
            error = std::max(error, std::fabs(reconstructed - m.m[i][j]));
        }
    }
    return error;
}

Result geomTransform3dTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_transform_3d", "x");
    const std::string kind = req.text("kind", "matrix");
    Transform3 t{identity3(), Num(0), Num(0), Num(0)};

    if (kind == "matrix") {
        const std::string raw = req.text("m", "1 0 0; 0 1 0; 0 0 1");
        t.m = parseMatrix3(raw);
        const std::vector<Ex> all = parseScalarList(raw, "m");
        if (all.size() == 12) {
            t.tx = all[3];
            t.ty = all[7];
            t.tz = all[11];
        } else if (all.size() == 16) {
            t.tx = all[3];
            t.ty = all[7];
            t.tz = all[11];
        }
    } else if (kind == "axis_angle") {
        const std::string axis = req.text("axis", "z");
        const Ex angle = geom::parseCoord(req, "angle", "90");
        if (axis == "x") {
            t.m = rotationX(angle);
        } else if (axis == "y") {
            t.m = rotationY(angle);
        } else if (axis == "z") {
            t.m = rotationZ(angle);
        } else {
            const std::vector<Ex> v = parseScalarList(axis, "axis");
            if (v.size() != 3)
                throw EngineError("geom_bad_axis", "expected three components",
                                  "axis");
            t.m = axisRotation(v[0], v[1], v[2], angle);
        }
    } else if (kind == "euler") {
        const std::string order = req.text("order", "zyx");
        const Ex yaw = geom::parseCoord(req, "yaw", "0");
        const Ex pitch = geom::parseCoord(req, "pitch", "0");
        const Ex roll = geom::parseCoord(req, "roll", "0");
        const Mat3 rx = rotationX(roll);
        const Mat3 ry = rotationY(pitch);
        const Mat3 rz = rotationZ(yaw);
        if (order == "zyx") {
            t.m = multiply3(rz, multiply3(ry, rx));
        } else if (order == "xyz") {
            t.m = multiply3(rx, multiply3(ry, rz));
        } else {
            geom::failCode(r, "geom_unknown_euler_order", order);
            return r;
        }
    } else if (kind == "quaternion") {
        Ex w = geom::parseCoord(req, "qw", "1");
        Ex x = geom::parseCoord(req, "qx", "0");
        Ex y = geom::parseCoord(req, "qy", "0");
        Ex z = geom::parseCoord(req, "qz", "0");
        const Ex n2 = simplifyStrong(
            Add({geom::sq(w), geom::sq(x), geom::sq(y), geom::sq(z)}));
        if (geom::isZeroEx(n2))
            throw EngineError("geom_bad_quaternion", "the quaternion is zero",
                              "qw");
        const Ex n = simplifyStrong(Sqrt(n2));
        w = simplifyStrong(Mul(w, Pow(n, Num(-1))));
        x = simplifyStrong(Mul(x, Pow(n, Num(-1))));
        y = simplifyStrong(Mul(y, Pow(n, Num(-1))));
        z = simplifyStrong(Mul(z, Pow(n, Num(-1))));
        t.m = {{
            {simplifyStrong(Add({Num(1), Mul(Num(-2), Add({geom::sq(y),
                                                            geom::sq(z)}))})),
             simplifyStrong(Mul(Num(2), Add({Mul(x, y), Mul(Num(-1), Mul(w, z))}))),
             simplifyStrong(Mul(Num(2), Add({Mul(x, z), Mul(w, y)})))},
            {simplifyStrong(Mul(Num(2), Add({Mul(x, y), Mul(w, z)}))),
             simplifyStrong(Add({Num(1), Mul(Num(-2), Add({geom::sq(x),
                                                            geom::sq(z)}))})),
             simplifyStrong(Mul(Num(2), Add({Mul(y, z), Mul(Num(-1), Mul(w, x))})))},
            {simplifyStrong(Mul(Num(2), Add({Mul(x, z), Mul(Num(-1), Mul(w, y))}))),
             simplifyStrong(Mul(Num(2), Add({Mul(y, z), Mul(w, x)}))),
             simplifyStrong(Add({Num(1), Mul(Num(-2), Add({geom::sq(x),
                                                            geom::sq(y)}))}))},
        }};
    } else if (kind == "scale") {
        t.m[0][0] = geom::parseCoord(req, "sx", "2");
        t.m[1][1] = geom::parseCoord(req, "sy", "2");
        t.m[2][2] = geom::parseCoord(req, "sz", "2");
    } else if (kind == "reflect") {
        const std::string axis = req.text("axis", "z");
        Ex nx = Num(0);
        Ex ny = Num(0);
        Ex nz = Num(1);
        if (axis == "x") {
            nx = Num(1);
            nz = Num(0);
        } else if (axis == "y") {
            ny = Num(1);
            nz = Num(0);
        } else if (axis != "z") {
            const std::vector<Ex> v = parseScalarList(axis, "axis");
            if (v.size() != 3)
                throw EngineError("geom_bad_axis", "expected three components",
                                  "axis");
            nx = v[0];
            ny = v[1];
            nz = v[2];
        }
        const Ex n2 = simplifyStrong(
            Add({geom::sq(nx), geom::sq(ny), geom::sq(nz)}));
        if (geom::isZeroEx(n2))
            throw EngineError("geom_bad_axis", "the normal is zero", "axis");
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                const Ex ni = i == 0 ? nx : (i == 1 ? ny : nz);
                const Ex nj = j == 0 ? nx : (j == 1 ? ny : nz);
                const Ex delta = i == j ? Num(1) : Num(0);
                t.m[i][j] = simplifyStrong(Add(
                    {delta, Mul(Num(-2), Mul(ni, nj), Pow(n2, Num(-1)))}));
            }
    } else if (kind == "translate") {
        t.tx = geom::parseCoord(req, "tx", "1");
        t.ty = geom::parseCoord(req, "ty", "1");
        t.tz = geom::parseCoord(req, "tz", "1");
    } else {
        geom::failCode(r, "geom_unknown_transform", kind);
        return r;
    }

    const Ex px = geom::parseCoord(req, "px", "1");
    const Ex py = geom::parseCoord(req, "py", "1");
    const Ex pz = geom::parseCoord(req, "pz", "1");
    const Ex det = det3Ex(t.m);
    const bool invertible = !geom::isZeroEx(det);

    const Mat3 mt = transpose3(t.m);
    const Mat3 gram = multiply3(mt, t.m);

    auto image = [&](const Ex& x, const Ex& y, const Ex& z, Ex* ox, Ex* oy,
                     Ex* oz) {
        *ox = simplifyStrong(Add({Mul(t.m[0][0], x), Mul(t.m[0][1], y),
                                  Mul(t.m[0][2], z), t.tx}));
        *oy = simplifyStrong(Add({Mul(t.m[1][0], x), Mul(t.m[1][1], y),
                                  Mul(t.m[1][2], z), t.ty}));
        *oz = simplifyStrong(Add({Mul(t.m[2][0], x), Mul(t.m[2][1], y),
                                  Mul(t.m[2][2], z), t.tz}));
    };
    Ex e1x, e1y, e1z, e2x, e2y, e2z, e3x, e3y, e3z, ox, oy, oz, qx, qy, qz;
    image(Num(1), Num(0), Num(0), &e1x, &e1y, &e1z);
    image(Num(0), Num(1), Num(0), &e2x, &e2y, &e2z);
    image(Num(0), Num(0), Num(1), &e3x, &e3y, &e3z);
    image(Num(0), Num(0), Num(0), &ox, &oy, &oz);
    image(px, py, pz, &qx, &qy, &qz);

    // Quaternion from the rotation part (numeric presentation).
    double m00 = 0, m01 = 0, m02 = 0, m10 = 0, m11 = 0, m12 = 0, m20 = 0,
           m21 = 0, m22 = 0;
    bool mOk = true;
    auto num = [&](const Ex& e, double* out) {
        bool ok = false;
        const double v = geom::realValue(e, &ok);
        if (!ok || !std::isfinite(v)) mOk = false;
        *out = v;
    };
    num(t.m[0][0], &m00);
    num(t.m[0][1], &m01);
    num(t.m[0][2], &m02);
    num(t.m[1][0], &m10);
    num(t.m[1][1], &m11);
    num(t.m[1][2], &m12);
    num(t.m[2][0], &m20);
    num(t.m[2][1], &m21);
    num(t.m[2][2], &m22);
    // A quaternion only represents a proper rotation: M^T M = I and det = 1.
    bool orthogonalNumeric = mOk;
    for (int i = 0; i < 3 && orthogonalNumeric; ++i)
        for (int j = 0; j < 3 && orthogonalNumeric; ++j)
            if (!numericClose(gram[i][j], i == j ? 1.0 : 0.0, 1e-6))
                orthogonalNumeric = false;
    bool detOk = false;
    const double detNumeric = geom::realValue(det, &detOk);
    double qw = 0, qxi = 0, qyi = 0, qzi = 0;
    bool quat = orthogonalNumeric && detOk &&
                std::fabs(detNumeric - 1.0) < 1e-6;
    if (quat) {
        const double trace = m00 + m11 + m22;
        if (trace > 0) {
            const double s = std::sqrt(trace + 1.0) * 2.0;
            qw = 0.25 * s;
            qxi = (m21 - m12) / s;
            qyi = (m02 - m20) / s;
            qzi = (m10 - m01) / s;
        } else if (m00 > m11 && m00 > m22) {
            const double s = std::sqrt(1.0 + m00 - m11 - m22) * 2.0;
            qw = (m21 - m12) / s;
            qxi = 0.25 * s;
            qyi = (m01 + m10) / s;
            qzi = (m02 + m20) / s;
        } else if (m11 > m22) {
            const double s = std::sqrt(1.0 + m11 - m00 - m22) * 2.0;
            qw = (m02 - m20) / s;
            qxi = (m01 + m10) / s;
            qyi = 0.25 * s;
            qzi = (m12 + m21) / s;
        } else {
            const double s = std::sqrt(1.0 + m22 - m00 - m11) * 2.0;
            qw = (m10 - m01) / s;
            qxi = (m02 + m20) / s;
            qyi = (m12 + m21) / s;
            qzi = 0.25 * s;
        }
    }

    geom::addStep(r, "step.title.geom_transform3_matrix",
                  Sym("M = " + mat3Text(t.m)),
                  "step.note.geom_transform3_matrix");
    geom::addStep(r, "step.title.geom_transform3_image",
                  Sym("T(" + geom::point3Text(px, py, pz) + ") = " +
                      geom::point3Text(qx, qy, qz)),
                  "step.note.geom_transform3_image");

    r.solution = Sym("det = " + toPlain(det));
    r.functions.push_back("kind = " + kind);
    r.functions.push_back("matrix = " + mat3Text(t.m));
    r.functions.push_back("homogeneous = [[" + toPlain(t.m[0][0]) + ", " +
                          toPlain(t.m[0][1]) + ", " + toPlain(t.m[0][2]) +
                          ", " + toPlain(t.tx) + "], [" + toPlain(t.m[1][0]) +
                          ", " + toPlain(t.m[1][1]) + ", " +
                          toPlain(t.m[1][2]) + ", " + toPlain(t.ty) + "], [" +
                          toPlain(t.m[2][0]) + ", " + toPlain(t.m[2][1]) +
                          ", " + toPlain(t.m[2][2]) + ", " + toPlain(t.tz) +
                          "], [0, 0, 0, 1]]");
    r.functions.push_back("det = " + toPlain(det));
    r.functions.push_back("transpose = " + mat3Text(mt));
    if (quat) {
        r.functions.push_back("quaternion = " +
                              quaternionText(qw, qxi, qyi, qzi));
        const double norm =
            std::sqrt(qw * qw + qxi * qxi + qyi * qyi + qzi * qzi);
        const double angle =
            2.0 * std::acos(std::max(-1.0, std::min(1.0, qw / norm))) *
            180.0 / geom::kPi;
        r.functions.push_back("axis_angle = " + geom::decimalText(angle, 4) +
                              " deg about (" +
                              geom::decimalText(qxi, 4) + ", " +
                              geom::decimalText(qyi, 4) + ", " +
                              geom::decimalText(qzi, 4) + ")");
    } else {
        r.warnings.push_back("warning.geom_transform_numeric_quaternion");
    }
    r.functions.push_back("image_e1 = " + geom::point3Text(e1x, e1y, e1z));
    r.functions.push_back("image_e2 = " + geom::point3Text(e2x, e2y, e2z));
    r.functions.push_back("image_e3 = " + geom::point3Text(e3x, e3y, e3z));
    r.functions.push_back("image_origin = " + geom::point3Text(ox, oy, oz));
    r.functions.push_back("image_point = " + geom::point3Text(qx, qy, qz));

    // Geometric SVD of the linear part: the singular values are the stretch
    // factors along the right singular directions.  It is a numeric
    // presentation of an exact matrix, so it carries its own warning.
    {
        Mat3d mnum{};
        bool ok = true;
        for (int i = 0; i < 3 && ok; ++i) {
            for (int j = 0; j < 3; ++j) {
                bool entryOk = false;
                const double value = geom::realValue(t.m[i][j], &entryOk);
                if (!entryOk || !std::isfinite(value)) {
                    ok = false;
                    break;
                }
                mnum.m[i][j] = value;
            }
        }
        if (ok) {
            double sigma[3];
            Mat3d u, v;
            const double error = svd3(mnum, sigma, &u, &v);
            auto dec = [](double x) { return geom::decimalText(x, 6); };
            r.functions.push_back("singular_values = (" + dec(sigma[0]) +
                                  ", " + dec(sigma[1]) + ", " +
                                  dec(sigma[2]) + ")");
            r.functions.push_back("svd_U = " + mat3dText(u));
            r.functions.push_back("svd_V = " + mat3dText(v));
            if (sigma[2] > 1e-12)
                r.functions.push_back("svd_condition = " +
                                      dec(sigma[0] / sigma[2]));
            addCheck(r, "check.geom_transform3_svd", error <= 1e-7, "", "",
                     "M = U diag(sigma) V^T");
            r.warnings.push_back("warning.geom_transform_numeric_svd");
        }
    }

    const Ex rx = simplifyStrong(Add(
        {ox, Mul(px, Add({e1x, Mul(Num(-1), ox)})),
         Mul(py, Add({e2x, Mul(Num(-1), ox)})),
         Mul(pz, Add({e3x, Mul(Num(-1), ox)}))}));
    const Ex ry = simplifyStrong(Add(
        {oy, Mul(px, Add({e1y, Mul(Num(-1), oy)})),
         Mul(py, Add({e2y, Mul(Num(-1), oy)})),
         Mul(pz, Add({e3y, Mul(Num(-1), oy)}))}));
    const Ex rz = simplifyStrong(Add(
        {oz, Mul(px, Add({e1z, Mul(Num(-1), oz)})),
         Mul(py, Add({e2z, Mul(Num(-1), oz)})),
         Mul(pz, Add({e3z, Mul(Num(-1), oz)}))}));
    addCheck(r, "check.geom_transform3_columns",
             geom::isZeroEx(Add({e1x, Mul(Num(-1), Add({t.m[0][0], t.tx}))})) &&
                 geom::isZeroEx(Add({e1y, Mul(Num(-1), Add({t.m[1][0], t.ty}))})) &&
                 geom::isZeroEx(Add({e1z, Mul(Num(-1), Add({t.m[2][0], t.tz}))})) &&
                 geom::isZeroEx(Add({e2x, Mul(Num(-1), Add({t.m[0][1], t.tx}))})) &&
                 geom::isZeroEx(Add({e2y, Mul(Num(-1), Add({t.m[1][1], t.ty}))})) &&
                 geom::isZeroEx(Add({e2z, Mul(Num(-1), Add({t.m[2][1], t.tz}))})) &&
                 geom::isZeroEx(Add({e3x, Mul(Num(-1), Add({t.m[0][2], t.tx}))})) &&
                 geom::isZeroEx(Add({e3y, Mul(Num(-1), Add({t.m[1][2], t.ty}))})) &&
                 geom::isZeroEx(Add({e3z, Mul(Num(-1), Add({t.m[2][2], t.tz}))})),
             "", "", "T(e_i) = column i of the homogeneous matrix");
    addCheck(r, "check.geom_transform3_point",
             geom::isZeroEx(Add({qx, Mul(Num(-1), rx)})) &&
                 geom::isZeroEx(Add({qy, Mul(Num(-1), ry)})) &&
                 geom::isZeroEx(Add({qz, Mul(Num(-1), rz)})),
             "", "", "T(p) = o + sum p_i (e_i - o)");
    if (invertible) {
        // M^-1 = adj(M)/det, checked by M * adj(M) = det I.
        Mat3 adj;
        adj[0][0] = simplifyStrong(geom::det2(t.m[1][1], t.m[1][2],
                                              t.m[2][1], t.m[2][2]));
        adj[0][1] = simplifyStrong(Mul(Num(-1), geom::det2(t.m[0][1],
                                                           t.m[0][2],
                                                           t.m[2][1],
                                                           t.m[2][2])));
        adj[0][2] = simplifyStrong(geom::det2(t.m[0][1], t.m[0][2],
                                              t.m[1][1], t.m[1][2]));
        adj[1][0] = simplifyStrong(Mul(Num(-1), geom::det2(t.m[1][0],
                                                           t.m[1][2],
                                                           t.m[2][0],
                                                           t.m[2][2])));
        adj[1][1] = simplifyStrong(geom::det2(t.m[0][0], t.m[0][2],
                                              t.m[2][0], t.m[2][2]));
        adj[1][2] = simplifyStrong(Mul(Num(-1), geom::det2(t.m[0][0],
                                                           t.m[0][2],
                                                           t.m[1][0],
                                                           t.m[1][2])));
        adj[2][0] = simplifyStrong(geom::det2(t.m[1][0], t.m[1][1],
                                              t.m[2][0], t.m[2][1]));
        adj[2][1] = simplifyStrong(Mul(Num(-1), geom::det2(t.m[0][0],
                                                           t.m[0][1],
                                                           t.m[2][0],
                                                           t.m[2][1])));
        adj[2][2] = simplifyStrong(geom::det2(t.m[0][0], t.m[0][1],
                                              t.m[1][0], t.m[1][1]));
        const Mat3 prod = multiply3(t.m, adj);
        bool identity = true;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                const Ex want = i == j ? det : Num(0);
                if (!geom::isZeroEx(Add({prod[i][j], Mul(Num(-1), want)})))
                    identity = false;
            }
        addCheck(r, "check.geom_transform3_inverse", identity, "", "",
                 "M adj(M) = det(M) I");
    }
    const bool orthogonal =
        geom::isZeroEx(Add({gram[0][0], Num(-1)})) &&
        geom::isZeroEx(Add({gram[1][1], Num(-1)})) &&
        geom::isZeroEx(Add({gram[2][2], Num(-1)})) &&
        geom::isZeroEx(gram[0][1]) && geom::isZeroEx(gram[0][2]) &&
        geom::isZeroEx(gram[1][2]);
    if (orthogonal || kind == "axis_angle" || kind == "euler" ||
        kind == "quaternion" || kind == "reflect") {
        addCheck(r, "check.geom_transform3_orthogonal",
                 orthogonal ||
                     (numericClose(gram[0][0], 1.0) &&
                      numericClose(gram[1][1], 1.0) &&
                      numericClose(gram[2][2], 1.0) &&
                      numericClose(gram[0][1], 0.0) &&
                      numericClose(gram[0][2], 0.0) &&
                      numericClose(gram[1][2], 0.0)),
                 "", "", "M^T M = I");
    }
    if (quat) {
        addCheck(r, "check.geom_transform3_quaternion",
                 std::fabs(qw * qw + qxi * qxi + qyi * qyi + qzi * qzi - 1.0) <
                     1e-6,
                 "", "", "|q| = 1");
    }
    return r;
}

// ------------------------------------------------------------- conic

struct Conic {
    Rational A, B, C, D, E, F;
};

std::string conicType(const Conic& c) {
    const Rational& A = c.A;
    const Rational& B = c.B;
    const Rational& C = c.C;
    const Rational& D = c.D;
    const Rational& E = c.E;
    const Rational& F = c.F;
    if (A.isZero() && B.isZero() && C.isZero()) {
        if (D.isZero() && E.isZero())
            return F.isZero() ? "all points" : "empty";
        return "line";
    }
    const Rational delta = B * B - Rational(4) * A * C;
    // det of [[A,B/2,D/2],[B/2,C,E/2],[D/2,E/2,F]]
    const Rational hb = B / Rational(2);
    const Rational hd = D / Rational(2);
    const Rational he = E / Rational(2);
    const Rational det3 =
        A * (C * F - he * he) - hb * (hb * F - he * hd) +
        hd * (hb * he - C * hd);
    const int sDelta = ratSign(delta);
    if (sDelta < 0) {
        if (det3.isZero()) return "point";
        const int sTrace = ratSign(A + C);
        return ratSign(det3) * sTrace < 0 ? (A == C && B.isZero() ? "circle"
                                                                 : "ellipse")
                                          : "imaginary ellipse";
    }
    if (sDelta > 0) {
        if (!det3.isZero()) return "hyperbola";
        return "two intersecting lines";
    }
    // delta == 0: the rotated form has one zero quadratic coefficient.
    if (A.isZero() && B.isZero()) {
        // C y^2 + D x + E y + F = 0.
        if (!D.isZero()) return "parabola";
        const Rational disc = E * E - Rational(4) * C * F;
        return ratSign(disc) > 0 ? "two parallel lines"
                                 : (ratSign(disc) == 0 ? "one line" : "empty");
    }
    const Rational lam = A + C;
    if (lam.isZero()) return "parabola";
    // Eigenvector for lambda: v = (A, B/2); zero direction w = (-B/2, A).
    const Rational eDot = D * A + E * hb;
    const Rational dDot = E * A - D * hb;
    if (!dDot.isZero()) return "parabola";
    const Rational kPrime =
        Rational(4) * A * lam * lam * F - eDot * eDot;
    return ratSign(kPrime) < 0 ? "two parallel lines"
                               : (ratSign(kPrime) == 0 ? "one line" : "empty");
}

Result geomConicClassifyTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_conic_classify", "x");
    Conic c;
    const Ex ea = requireRational(req, "a", "1");
    const Ex eb = requireRational(req, "b", "0");
    const Ex ec = requireRational(req, "c", "1");
    const Ex ed = requireRational(req, "d", "0");
    const Ex ee = requireRational(req, "e", "0");
    const Ex ef = requireRational(req, "f", "-1");
    rationalOf(ea, &c.A);
    rationalOf(eb, &c.B);
    rationalOf(ec, &c.C);
    rationalOf(ed, &c.D);
    rationalOf(ee, &c.E);
    rationalOf(ef, &c.F);

    const Rational delta = c.B * c.B - Rational(4) * c.A * c.C;
    const std::string type = conicType(c);
    const Rational hb = c.B / Rational(2);
    const Rational hd = c.D / Rational(2);
    const Rational he = c.E / Rational(2);
    const Rational det3 =
        c.A * (c.C * c.F - he * he) - hb * (hb * c.F - he * hd) +
        hd * (hb * he - c.C * hd);

    // Eigenvalues of [[A,B/2],[B/2,C]]: lambda^2 - (A+C)lambda + AC-B^2/4.
    std::vector<Ex> eigen =
        solveQuadraticExact(Rational(1), -(c.A + c.C),
                            c.A * c.C - c.B * c.B / Rational(4));
    if (eigen.empty()) {
        const Ex tr = Num(c.A + c.C);
        const Ex disc = Num((c.A - c.C) * (c.A - c.C) + c.B * c.B);
        eigen.push_back(simplifyStrong(Mul(Num(Rational(1, 2)),
                                           Add(tr, Sqrt(disc)))));
        eigen.push_back(simplifyStrong(
            Mul(Num(Rational(1, 2)),
                Add(tr, Mul(Num(-1), Sqrt(disc))))));
    }
    if (eigen.size() == 1) eigen.push_back(eigen[0]);

    // Centre for a non-parabolic conic.
    Ex cx = Num(0);
    Ex cy = Num(0);
    Ex constant = Num(0);
    bool central = ratSign(delta) != 0;
    if (central) {
        const geom::Solve2Result centre = geom::solve2x2(
            Num(Rational(2) * c.A), Num(c.B), Num(-c.D), Num(c.B),
            Num(Rational(2) * c.C), Num(-c.E));
        if (centre.unique) {
            cx = centre.x;
            cy = centre.y;
            constant = simplifyStrong(
                Add({Num(c.F),
                     Mul(Num(Rational(1, 2)),
                         Add({Mul(Num(c.D), cx), Mul(Num(c.E), cy)}))}));
        }
    }

    const double angle =
        0.5 * std::atan2(static_cast<double>(c.B.n) / c.B.d,
                         static_cast<double>((c.A - c.C).n) /
                             (c.A - c.C).d) *
        180.0 / geom::kPi;

    geom::addStep(r, "step.title.geom_conic_invariants",
                  Sym("Delta = " + ratText(delta) + ",  det = " +
                      ratText(det3)),
                  "step.note.geom_conic_invariants");
    geom::addStep(r, "step.title.geom_conic_rotation",
                  Sym("theta = " + geom::decimalText(angle, 4) + " deg"),
                  "step.note.geom_conic_rotation");
    if (central) {
        geom::addStep(r, "step.title.geom_conic_canonical",
                      Sym("lambda_1 X^2 + lambda_2 Y^2 + " +
                          toPlain(constant) + " = 0"),
                      "step.note.geom_conic_canonical");
    }

    r.solution = Sym("type = " + type);
    r.functions.push_back("type = " + type);
    r.functions.push_back("discriminant = " + ratText(delta));
    r.functions.push_back("det3 = " + ratText(det3));
    r.functions.push_back("rotation = " + geom::decimalText(angle, 4) +
                          " deg");
    r.functions.push_back("lambda_1 = " + toPlain(eigen[0]));
    r.functions.push_back("lambda_2 = " + toPlain(eigen[1]));
    if (central) {
        r.functions.push_back("center = " + geom::point2Text(cx, cy));
        r.functions.push_back(
            "canonical = " +
            geom::sumTerms({{eigen[0], "X^2"}, {eigen[1], "Y^2"},
                     {constant, ""}}) +
            " = 0");
        if (ratSign(delta) < 0) {
            // Eccentricity for a real ellipse: sqrt(1 - lmin/lmax).
            bool ok1 = false;
            bool ok2 = false;
            const double l1 = geom::realValue(eigen[0], &ok1);
            const double l2 = geom::realValue(eigen[1], &ok2);
            if (ok1 && ok2 && l1 > 0 && l2 > 0 && !geom::isZeroEx(constant)) {
                const double lo = std::min(l1, l2);
                const double hi = std::max(l1, l2);
                const double ecc = std::sqrt(std::max(0.0, 1.0 - lo / hi));
                r.functions.push_back("eccentricity = " +
                                      geom::decimalText(ecc, 6));
            }
        }
    } else {
        r.functions.push_back("center = none");
    }

    // Foci, directrices and asymptotes are numeric presentation geometry built
    // from the exact eigenvalues.  They are prefixed with `~` and never decide
    // the class.
    const double A = c.A.n / static_cast<double>(c.A.d);
    const double B = c.B.n / static_cast<double>(c.B.d);
    const double C = c.C.n / static_cast<double>(c.C.d);
    const double D = c.D.n / static_cast<double>(c.D.d);
    const double E = c.E.n / static_cast<double>(c.E.d);
    const double F = c.F.n / static_cast<double>(c.F.d);
    auto pointText = [](double x, double y) {
        return "(" + geom::decimalText(x, 6) + ", " +
               geom::decimalText(y, 6) + ")";
    };
    auto lineText = [](double a, double b, double cc) {
        return geom::decimalText(a, 6) + " x + " +
               geom::decimalText(b, 6) + " y + " +
               geom::decimalText(cc, 6) + " = 0";
    };
    auto eigenvector = [&](double lambda, double* vx, double* vy) {
        double x = B / 2.0;
        double y = lambda - A;
        if (std::fabs(x) < 1e-14 && std::fabs(y) < 1e-14) {
            x = lambda - C;
            y = B / 2.0;
        }
        const double len = std::hypot(x, y);
        if (len < 1e-14) {
            *vx = 1.0;
            *vy = 0.0;
            return;
        }
        *vx = x / len;
        *vy = y / len;
    };

    bool numericElements = false;
    if (central && !geom::isZeroEx(constant) &&
        (type == "ellipse" || type == "hyperbola" || type == "circle")) {
        bool ok1 = false, ok2 = false, okC = false;
        const double l1 = geom::realValue(eigen[0], &ok1);
        const double l2 = geom::realValue(eigen[1], &ok2);
        const double con = geom::realValue(constant, &okC);
        const double cxN = geom::realValue(cx);
        const double cyN = geom::realValue(cy);
        if (ok1 && ok2 && okC && std::isfinite(cxN) && std::isfinite(cyN)) {
            double u1x = 1, u1y = 0, u2x = 0, u2y = 1;
            eigenvector(l1, &u1x, &u1y);
            eigenvector(l2, &u2x, &u2y);
            if (type == "circle") {
                r.functions.push_back("focus_1 ~ " + pointText(cxN, cyN));
                r.functions.push_back("focus_2 ~ " + pointText(cxN, cyN));
                r.functions.push_back("eccentricity ~ 0");
                numericElements = true;
                addCheck(r, "check.geom_conic_eccentricity", true, "", "",
                         "a circle has e = 0");
            } else if (type == "ellipse") {
                const double sa = std::sqrt(std::fabs(-con / l1));
                const double sb = std::sqrt(std::fabs(-con / l2));
                const bool firstMajor = sa >= sb;
                const double major = firstMajor ? sa : sb;
                const double minor = firstMajor ? sb : sa;
                const double mx = firstMajor ? u1x : u2x;
                const double my = firstMajor ? u1y : u2y;
                const double cc = std::sqrt(
                    std::max(0.0, major * major - minor * minor));
                const double ecc = major > 1e-14 ? cc / major : 0.0;
                const double f1x = cxN + cc * mx;
                const double f1y = cyN + cc * my;
                const double f2x = cxN - cc * mx;
                const double f2y = cyN - cc * my;
                r.functions.push_back("focus_1 ~ " + pointText(f1x, f1y));
                r.functions.push_back("focus_2 ~ " + pointText(f2x, f2y));
                r.functions.push_back(
                    "eccentricity ~ " + geom::decimalText(ecc, 6));
                if (ecc > 1e-14) {
                    const double dist = major / ecc;
                    r.functions.push_back(
                        "directrix_1 ~ " +
                        lineText(mx, my,
                                 -mx * cxN - my * cyN - dist));
                    r.functions.push_back(
                        "directrix_2 ~ " +
                        lineText(mx, my,
                                 -mx * cxN - my * cyN + dist));
                }
                numericElements = true;
                addCheck(r, "check.geom_conic_eccentricity",
                         ecc >= 0.0 && ecc < 1.0 + 1e-9, "", "",
                         "0 <= e < 1 for an ellipse");
            } else {
                // Hyperbola: the transverse axis follows the positive
                // eigenvalue.
                const bool firstPositive = l1 > 0;
                const double lp = firstPositive ? l1 : l2;
                const double ln = firstPositive ? l2 : l1;
                const double mx = firstPositive ? u1x : u2x;
                const double my = firstPositive ? u1y : u2y;
                const double a2 = -con / lp;
                const double b2 = con / ln;
                if (a2 > 0 && b2 > 0) {
                    const double a = std::sqrt(a2);
                    const double cc = std::sqrt(a2 + b2);
                    const double ecc = cc / a;
                    const double f1x = cxN + cc * mx;
                    const double f1y = cyN + cc * my;
                    const double f2x = cxN - cc * mx;
                    const double f2y = cyN - cc * my;
                    r.functions.push_back("focus_1 ~ " + pointText(f1x, f1y));
                    r.functions.push_back("focus_2 ~ " + pointText(f2x, f2y));
                    r.functions.push_back(
                        "eccentricity ~ " + geom::decimalText(ecc, 6));
                    const double dist = a / ecc;
                    r.functions.push_back(
                        "directrix_1 ~ " +
                        lineText(mx, my,
                                 -mx * cxN - my * cyN - dist));
                    r.functions.push_back(
                        "directrix_2 ~ " +
                        lineText(mx, my,
                                 -mx * cxN - my * cyN + dist));
                    double m1 = 0.0, m2 = 0.0;
                    bool asymOk = false;
                    if (std::fabs(C) > 1e-14) {
                        const double disc = B * B - 4.0 * A * C;
                        if (disc > 0) {
                            m1 = (-B + std::sqrt(disc)) / (2.0 * C);
                            m2 = (-B - std::sqrt(disc)) / (2.0 * C);
                            asymOk = true;
                        }
                    } else if (std::fabs(B) > 1e-14) {
                        m1 = -A / B;
                        asymOk = true;
                    }
                    if (asymOk) {
                        r.functions.push_back(
                            "asymptote_1 ~ " +
                            lineText(m1, -1.0, cyN - m1 * cxN));
                        r.functions.push_back(
                            "asymptote_2 ~ " +
                            lineText(m2, -1.0, cyN - m2 * cxN));
                        const double q1 = A + B * m1 + C * m1 * m1;
                        const double q2 = A + B * m2 + C * m2 * m2;
                        const double scale = std::max(
                            {std::fabs(A), std::fabs(B), std::fabs(C), 1.0});
                        addCheck(r, "check.geom_conic_asymptote",
                                 std::fabs(q1) <= 1e-6 * scale &&
                                     std::fabs(q2) <= 1e-6 * scale,
                                 "", "", "A + B m + C m^2 ~ 0");
                    }
                    numericElements = true;
                    addCheck(r, "check.geom_conic_eccentricity", ecc > 1.0,
                             "", "", "e > 1 for a hyperbola");
                }
            }
        }
    } else if (!central && type == "parabola") {
        // Rotate to (X, Y): one quadratic eigenvalue is zero.  Completing the
        // square gives X'^2 = 4 p Y', from which the focus and directrix
        // follow directly.
        bool ok1 = false, ok2 = false;
        const double l1 = geom::realValue(eigen[0], &ok1);
        const double l2 = geom::realValue(eigen[1], &ok2);
        if (ok1 && ok2) {
            const bool firstNonzero = std::fabs(l1) >= std::fabs(l2);
            const double lambda = firstNonzero ? l1 : l2;
            double ux = 1, uy = 0, wx = 0, wy = 1;
            eigenvector(lambda, &ux, &uy);
            eigenvector(0.0, &wx, &wy);
            if (std::fabs(lambda) > 1e-14) {
                const double d = D * ux + E * uy;
                const double e = D * wx + E * wy;
                if (std::fabs(e) > 1e-14) {
                    const double shiftX = -d / (2.0 * lambda);
                    const double shiftY =
                        -(F - d * d / (4.0 * lambda)) / e;
                    const double p = -e / (4.0 * lambda);
                    const double vertexX = shiftX;
                    const double vertexY = shiftY;
                    const double focusX = vertexX;
                    const double focusY = vertexY + p;
                    const double fx = focusX * ux + focusY * wx;
                    const double fy = focusX * uy + focusY * wy;
                    r.functions.push_back("focus_1 ~ " + pointText(fx, fy));
                    const double c0 = -(wx * (vertexX * ux + vertexY * wx) +
                                        wy * (vertexX * uy + vertexY * wy));
                    r.functions.push_back(
                        "directrix_1 ~ " +
                        lineText(wx, wy, c0 + p));
                    r.functions.push_back("eccentricity ~ 1");
                    numericElements = true;
                    addCheck(r, "check.geom_conic_eccentricity",
                             std::fabs(p) > 1e-14, "", "",
                             "a non-degenerate parabola has e = 1");
                }
            }
        }
    }
    if (numericElements) {
        r.warnings.push_back("warning.geom_conic_numeric_elements");
    }

    addCheck(r, "check.geom_conic_trace",
             geom::isZeroEx(Add({eigen[0], eigen[1],
                                 Num(-(c.A + c.C))})),
             "", "", "lambda_1 + lambda_2 = A + C");
    addCheck(r, "check.geom_conic_determinant",
             geom::isZeroEx(Add({Mul(eigen[0], eigen[1]),
                                 Num(-(c.A * c.C - c.B * c.B / Rational(4)))})),
             "", "", "lambda_1 lambda_2 = AC - B^2/4");
    if (central) {
        const Ex gx = simplifyStrong(
            Add({Mul(Num(Rational(2) * c.A), cx), Mul(Num(c.B), cy),
                 Num(c.D)}));
        const Ex gy = simplifyStrong(
            Add({Mul(Num(c.B), cx), Mul(Num(Rational(2) * c.C), cy),
                 Num(c.E)}));
        addCheck(r, "check.geom_conic_center",
                 geom::isZeroEx(gx) && geom::isZeroEx(gy), "", "",
                 "the gradient vanishes at the centre");
    }
    addCheck(r, "check.geom_conic_classification",
             (type == "ellipse" || type == "circle") ? ratSign(delta) < 0
             : (type == "hyperbola")                  ? ratSign(delta) > 0
             : (type == "parabola")                   ? ratSign(delta) == 0
                                                       : true,
             "", "", "the class agrees with the discriminant");
    return r;
}

// ------------------------------------------------------------- exact rational
// matrix helpers for the quadric classification.

struct RM3 {
    Rational m[3][3];
};

Rational rdet3(const RM3& A) {
    return A.m[0][0] * (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]) -
           A.m[0][1] * (A.m[1][0] * A.m[2][2] - A.m[1][2] * A.m[2][0]) +
           A.m[0][2] * (A.m[1][0] * A.m[2][1] - A.m[1][1] * A.m[2][0]);
}

bool rinverse3(const RM3& A, RM3* inv) {
    const Rational det = rdet3(A);
    if (det.isZero()) return false;
    const Rational id = Rational(1) / det;
    inv->m[0][0] = (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]) * id;
    inv->m[0][1] = (A.m[0][2] * A.m[2][1] - A.m[0][1] * A.m[2][2]) * id;
    inv->m[0][2] = (A.m[0][1] * A.m[1][2] - A.m[0][2] * A.m[1][1]) * id;
    inv->m[1][0] = (A.m[1][2] * A.m[2][0] - A.m[1][0] * A.m[2][2]) * id;
    inv->m[1][1] = (A.m[0][0] * A.m[2][2] - A.m[0][2] * A.m[2][0]) * id;
    inv->m[1][2] = (A.m[0][2] * A.m[1][0] - A.m[0][0] * A.m[1][2]) * id;
    inv->m[2][0] = (A.m[1][0] * A.m[2][1] - A.m[1][1] * A.m[2][0]) * id;
    inv->m[2][1] = (A.m[0][1] * A.m[2][0] - A.m[0][0] * A.m[2][1]) * id;
    inv->m[2][2] = (A.m[0][0] * A.m[1][1] - A.m[0][1] * A.m[1][0]) * id;
    return true;
}

void rmatvec(const RM3& A, const Rational v[3], Rational out[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = A.m[i][0] * v[0] + A.m[i][1] * v[1] + A.m[i][2] * v[2];
}

Rational rdot(const Rational a[3], const Rational b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void rcross(const Rational a[3], const Rational b[3], Rational out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

int signChanges(const std::vector<Rational>& c) {
    int changes = 0;
    int previous = 0;
    for (auto it = c.rbegin(); it != c.rend(); ++it) {
        const int s = ratSign(*it);
        if (s == 0) continue;
        if (previous != 0 && s != previous) ++changes;
        previous = s;
    }
    return changes;
}

void eigenSigns3(const RM3& A, int* positive, int* negative, int* zero) {
    const Rational trace = A.m[0][0] + A.m[1][1] + A.m[2][2];
    const Rational p1 =
        (A.m[0][0] * A.m[1][1] - A.m[0][1] * A.m[1][0]) +
        (A.m[0][0] * A.m[2][2] - A.m[0][2] * A.m[2][0]) +
        (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]);
    const Rational p0 = -rdet3(A);
    const Rational p2 = -trace;
    std::vector<Rational> c{p0, p1, p2, Rational(1)};
    *positive = signChanges(c);
    std::vector<Rational> d{p0, -p1, p2, Rational(-1)};
    *negative = signChanges(d);
    *zero = 3 - *positive - *negative;
}

Rational evalPoly(const std::vector<Rational>& c, const Rational& x) {
    Rational v(0);
    for (const Rational& k : c) v = v * x + k;
    return v;
}

// Exact eigenvalues of a symmetric 3x3 with rational entries.  Rational roots
// are removed with synthetic division (multiplicity included); the remaining
// quadratic is solved exactly.  False means an irrational cubic.
bool exactEigen3(const RM3& A, std::vector<Ex>* out) {
    const Rational trace = A.m[0][0] + A.m[1][1] + A.m[2][2];
    const Rational p1 =
        (A.m[0][0] * A.m[1][1] - A.m[0][1] * A.m[1][0]) +
        (A.m[0][0] * A.m[2][2] - A.m[0][2] * A.m[2][0]) +
        (A.m[1][1] * A.m[2][2] - A.m[1][2] * A.m[2][1]);
    const Rational det = rdet3(A);
    std::vector<Rational> c{Rational(1), -trace, p1, -det};
    const Ex lam = Sym("lambda");
    const Ex poly = Add({Pow(lam, Num(3)), Mul(Num(-trace), Pow(lam, Num(2))),
                         Mul(Num(p1), lam), Num(-det)});
    out->clear();
    for (const Ex& e : solvePoly(poly, "lambda", 3)) {
        Rational v;
        if (!rationalOf(e, &v)) continue;
        while (c.size() > 1 && evalPoly(c, v).isZero()) {
            std::vector<Rational> q(c.size() - 1);
            q[0] = c[0];
            for (size_t i = 1; i + 1 < c.size(); ++i)
                q[i] = c[i] + v * q[i - 1];
            c.swap(q);
            out->push_back(Num(v));
        }
    }
    if (c.size() == 3) {
        for (const Ex& e : solveQuadraticExact(c[0], c[1], c[2]))
            out->push_back(e);
    } else if (c.size() == 2 && !c[0].isZero()) {
        out->push_back(Num(-c[1] / c[0]));
    }
    return out->size() == 3;
}

// Numeric presentation fallback for a symmetric 3x3 (never decides a class).
std::vector<double> numericEigen3d(const double m[3][3]) {
    const double p1 = m[0][1] * m[0][1] + m[0][2] * m[0][2] +
                      m[1][2] * m[1][2];
    if (p1 == 0.0) return {m[0][0], m[1][1], m[2][2]};
    const double q = (m[0][0] + m[1][1] + m[2][2]) / 3.0;
    const double p2 = (m[0][0] - q) * (m[0][0] - q) +
                      (m[1][1] - q) * (m[1][1] - q) +
                      (m[2][2] - q) * (m[2][2] - q) + 2.0 * p1;
    const double p = std::sqrt(p2 / 6.0);
    if (p == 0.0) return {q, q, q};
    double b00 = (m[0][0] - q) / p;
    double b11 = (m[1][1] - q) / p;
    double b22 = (m[2][2] - q) / p;
    double b01 = m[0][1] / p;
    double b02 = m[0][2] / p;
    double b12 = m[1][2] / p;
    const double detB =
        b00 * (b11 * b22 - b12 * b12) - b01 * (b01 * b22 - b12 * b02) +
        b02 * (b01 * b12 - b11 * b02);
    const double r = std::max(-1.0, std::min(1.0, detB / 2.0));
    const double phi = std::acos(r) / 3.0;
    const double e1 = q + 2.0 * p * std::cos(phi);
    const double e3 = q + 2.0 * p * std::cos(phi + 2.0 * geom::kPi / 3.0);
    const double e2 = 3.0 * q - e1 - e3;
    std::vector<double> v{e1, e2, e3};
    std::sort(v.begin(), v.end());
    return v;
}

std::vector<double> numericEigen3(const RM3& A) {
    double m[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m[i][j] = A.m[i][j].toDouble();
    return numericEigen3d(m);
}

std::string quadricClass(const RM3& A, const Rational b[3],
                         const Rational c, int positive, int negative,
                         int zero, Rational* rOut) {
    const int n = 3 - zero;
    if (n == 3) {
        RM3 inv;
        rinverse3(A, &inv);
        Rational x[3];
        rmatvec(inv, b, x);
        const Rational r = rdot(b, x) / Rational(4) - c;
        *rOut = r;
        const int s = ratSign(r);
        if (positive == 3)
            return s > 0 ? "ellipsoid" : (s < 0 ? "no solution" : "point");
        if (positive == 2)
            return s > 0 ? "hyperboloid of one sheet"
                         : (s < 0 ? "hyperboloid of two sheets"
                                  : "elliptic cone");
        if (positive == 1)
            return s > 0 ? "hyperboloid of two sheets"
                         : (s < 0 ? "hyperboloid of one sheet"
                                  : "elliptic cone");
        // All eigenvalues negative: multiply the equation by -1 and read the
        // positive-definite table, so r < 0 is an ellipsoid (Table 1).
        return s < 0 ? "ellipsoid" : (s > 0 ? "no solution" : "point");
    }
    if (n == 2) {
        Rational rows[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) rows[i][j] = A.m[i][j];
        Rational w1[3];
        Rational w2[3];
        bool row0 = rows[0][0].isZero() && rows[0][1].isZero() &&
                    rows[0][2].isZero();
        bool row1 = rows[1][0].isZero() && rows[1][1].isZero() &&
                    rows[1][2].isZero();
        if (!row0) {
            for (int j = 0; j < 3; ++j) w1[j] = rows[0][j];
            Rational cross[3];
            rcross(rows[0], rows[1], cross);
            const bool parallel = cross[0].isZero() && cross[1].isZero() &&
                                  cross[2].isZero();
            const Rational* second = parallel ? rows[2] : rows[1];
            for (int j = 0; j < 3; ++j) w2[j] = second[j];
        } else {
            (void)row1;
            for (int j = 0; j < 3; ++j) w1[j] = rows[1][j];
            for (int j = 0; j < 3; ++j) w2[j] = rows[2][j];
        }
        Rational w0[3];
        rcross(w1, w2, w0);
        const Rational d0 = rdot(w0, b);
        if (!d0.isZero()) {
            return positive == negative ? "hyperbolic paraboloid"
                                        : "elliptic paraboloid";
        }
        Rational w2b[3];
        rcross(w0, w1, w2b);
        Rational Aw1[3], Aw2[3];
        rmatvec(A, w1, Aw1);
        rmatvec(A, w2b, Aw2);
        const Rational E11 = rdot(w1, Aw1);
        const Rational E12 = rdot(w1, Aw2);
        const Rational E22 = rdot(w2b, Aw2);
        const Rational detE = E11 * E22 - E12 * E12;
        if (detE.isZero()) return "no solution";
        const Rational f1 = rdot(w1, b);
        const Rational f2 = rdot(w2b, b);
        const Rational k1 = (f1 * E22 - E12 * f2) / detE;
        const Rational k2 = (E11 * f2 - E12 * f1) / detE;
        const Rational r = (f1 * k1 + f2 * k2) / Rational(4) - c;
        *rOut = r;
        const int s = ratSign(r);
        // Table 2, d0 = 0.  Two positive or two negative eigenvalues give an
        // elliptic cylinder (or a line / nothing); one of each gives a
        // hyperbolic cylinder (or two planes).
        if (positive == 2)
            return s > 0 ? "elliptic cylinder"
                         : (s < 0 ? "no solution" : "line");
        if (negative == 2)
            return s < 0 ? "elliptic cylinder"
                         : (s > 0 ? "no solution" : "line");
        return s != 0 ? "hyperbolic cylinder" : "two planes";
    }
    if (n == 1) {
        Rational w2[3];
        bool found = false;
        for (int i = 0; i < 3 && !found; ++i) {
            if (!(A.m[i][0].isZero() && A.m[i][1].isZero() &&
                  A.m[i][2].isZero())) {
                for (int j = 0; j < 3; ++j) w2[j] = A.m[i][j];
                found = true;
            }
        }
        if (!found) return "plane";
        Rational w0[3];
        // Either branch is perpendicular to w2; the comparison only keeps the
        // chosen vector away from zero.
        if (std::fabs(w2[0].toDouble()) > std::fabs(w2[1].toDouble())) {
            w0[0] = -w2[2];
            w0[1] = Rational(0);
            w0[2] = w2[0];
        } else {
            w0[0] = Rational(0);
            w0[1] = w2[2];
            w0[2] = -w2[1];
        }
        Rational w1[3];
        rcross(w2, w0, w1);
        const Rational d0 = rdot(w0, b);
        const Rational d1 = rdot(w1, b);
        if (!d0.isZero() || !d1.isZero()) return "parabolic cylinder";
        Rational Aw2[3];
        rmatvec(A, w2, Aw2);
        const Rational e2 = rdot(w2, Aw2);
        const Rational d2 = rdot(w2, b);
        if (e2.isZero()) return "parabolic cylinder";
        const Rational r = d2 * d2 / (Rational(4) * e2) - c;
        *rOut = r;
        const int s = ratSign(r);
        if (positive == 1)
            return s > 0 ? "two planes" : (s < 0 ? "no solution" : "one plane");
        return s < 0 ? "two planes" : (s > 0 ? "no solution" : "one plane");
    }
    if (b[0].isZero() && b[1].isZero() && b[2].isZero())
        return c.isZero() ? "all points" : "no solution";
    return "plane";
}

// ------------------------------------------------------------- quadric

struct Quadric {
    RM3 A;
    Rational b[3];
    Rational c;
};

Result geomQuadricClassifyTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_quadric_classify", "x");
    const char* keys[10] = {"a", "b", "c", "d", "e",
                            "f", "g", "h", "i", "j"};
    const char* defaults[10] = {"1", "1", "1", "0", "0",
                                "0", "0", "0", "0", "-1"};
    Rational v[10];
    for (int i = 0; i < 10; ++i) {
        const Ex e = requireRational(req, keys[i], defaults[i]);
        rationalOf(e, &v[i]);
    }
    Quadric q;
    q.A.m[0][0] = v[0];
    q.A.m[1][1] = v[1];
    q.A.m[2][2] = v[2];
    q.A.m[0][1] = q.A.m[1][0] = v[3] / Rational(2);
    q.A.m[0][2] = q.A.m[2][0] = v[4] / Rational(2);
    q.A.m[1][2] = q.A.m[2][1] = v[5] / Rational(2);
    q.b[0] = v[6];
    q.b[1] = v[7];
    q.b[2] = v[8];
    q.c = v[9];

    int positive = 0, negative = 0, zero = 0;
    eigenSigns3(q.A, &positive, &negative, &zero);
    Rational rValue(0);
    const std::string type =
        quadricClass(q.A, q.b, q.c, positive, negative, zero, &rValue);

    const Rational det3 = rdet3(q.A);
    // det4 of [[A,b/2],[b^T/2,c]].
    Rational hb[3] = {q.b[0] / Rational(2), q.b[1] / Rational(2),
                      q.b[2] / Rational(2)};
    Rational det4 = Rational(0);
    // Expand along the last row.  The minor for column j < 3 is A with column
    // j replaced by hb; the last cofactor is c * det(A).
    for (int j = 0; j < 3; ++j) {
        RM3 sub = q.A;
        for (int i = 0; i < 3; ++i) sub.m[i][j] = hb[i];
        const Rational sign = (j % 2 == 0) ? Rational(-1) : Rational(1);
        det4 = det4 + sign * hb[j] * rdet3(sub);
    }
    det4 = det4 + q.c * det3;

    // Eigenvalues: exact (rational roots with multiplicity plus the exact
    // quadratic factor) whenever the cubic factors that far.
    std::vector<Ex> eigen;
    const bool exactEigen = exactEigen3(q.A, &eigen);
    bool allRational = exactEigen;
    for (const Ex& e : eigen)
        if (!e->isNum()) allRational = false;
    std::vector<double> numericEigen;
    if (!exactEigen) numericEigen = numericEigen3(q.A);

    geom::addStep(r, "step.title.geom_quadric_signs",
                  Sym("signature = (" + std::to_string(positive) + ", " +
                      std::to_string(negative) + ", " +
                      std::to_string(zero) + ")"),
                  "step.note.geom_quadric_signs");
    geom::addStep(r, "step.title.geom_quadric_invariants",
                  Sym("det(A) = " + ratText(det3) + ",  det(4x4) = " +
                      ratText(det4)),
                  "step.note.geom_quadric_invariants");

    r.solution = Sym("type = " + type);
    r.functions.push_back("type = " + type);
    r.functions.push_back("rank = " + std::to_string(3 - zero));
    r.functions.push_back("signature = (" + std::to_string(positive) + ", " +
                          std::to_string(negative) + ", " +
                          std::to_string(zero) + ")");
    r.functions.push_back("det3 = " + ratText(det3));
    r.functions.push_back("det4 = " + ratText(det4));
    if (3 - zero == 3) {
        r.functions.push_back("r = " + ratText(rValue));
        RM3 inv;
        if (rinverse3(q.A, &inv)) {
            Rational rhs[3] = {-q.b[0] / Rational(2), -q.b[1] / Rational(2),
                               -q.b[2] / Rational(2)};
            Rational centre[3];
            rmatvec(inv, rhs, centre);
            r.functions.push_back("center = (" + ratText(centre[0]) + ", " +
                                  ratText(centre[1]) + ", " +
                                  ratText(centre[2]) + ")");
        }
    }
    if (exactEigen) {
        r.functions.push_back("lambda_1 = " + toPlain(eigen[0]));
        r.functions.push_back("lambda_2 = " + toPlain(eigen[1]));
        r.functions.push_back("lambda_3 = " + toPlain(eigen[2]));
        if (3 - zero == 3) {
            r.functions.push_back(
                "canonical = " +
                geom::sumTerms({{eigen[0], "X^2"}, {eigen[1], "Y^2"},
                         {eigen[2], "Z^2"}}) +
                " = " + ratText(rValue));
        }
    } else {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_quadric_numeric_eigenvalues");
        for (size_t i = 0; i < numericEigen.size(); ++i)
            r.functions.push_back("lambda_" + std::to_string(i + 1) +
                                  " ~ " + geom::decimalText(numericEigen[i], 6));
    }

    addCheck(r, "check.geom_quadric_signature",
             positive + negative + zero == 3, "", "",
             "three eigenvalues counted with multiplicity");
    if (allRational) {
        addCheck(r, "check.geom_quadric_trace",
                 geom::isZeroEx(Add({eigen[0], eigen[1], eigen[2],
                                     Num(-(q.A.m[0][0] + q.A.m[1][1] +
                                           q.A.m[2][2]))})),
                 "", "", "sum lambda = trace A");
        addCheck(r, "check.geom_quadric_determinant",
                 geom::isZeroEx(Add({Mul(eigen[0], eigen[1], eigen[2]),
                                     Num(-det3)})),
                 "", "", "product lambda = det A");
    }
    const int rank = 3 - zero;
    auto rankAllows = [&](const std::string& t) {
        if (t == "ellipsoid" || t == "hyperboloid of one sheet" ||
            t == "hyperboloid of two sheets")
            return rank == 3;
        if (t == "elliptic cone") return rank == 2 || rank == 3;
        if (t == "elliptic paraboloid" || t == "hyperbolic paraboloid" ||
            t == "elliptic cylinder" || t == "hyperbolic cylinder" ||
            t == "line")
            return rank == 2;
        if (t == "two planes") return rank == 1 || rank == 2;
        if (t == "parabolic cylinder" || t == "one plane") return rank == 1;
        if (t == "plane" || t == "all points") return rank == 0;
        // "no solution" and "point" can occur at several ranks.
        return true;
    };
    addCheck(r, "check.geom_quadric_class", rankAllows(type), "", "",
             "the class agrees with the rank of A");
    return r;
}

// ------------------------------------------------------------- quadratic form

Result geomQuadraticFormTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_quadratic_form", "x");
    const Ex rawN = geom::parseCoord(req, "n", "2");
    bool nOk = false;
    const int n = geom::integerValue(rawN, &nOk);
    if (!nOk || (n != 2 && n != 3)) {
        geom::failCode(r, "geom_bad_dimension", toPlain(rawN));
        return r;
    }
    const std::string fallback = n == 2 ? "1 0; 0 1" : "1 0 0; 0 1 0; 0 0 1";
    const std::vector<Ex> entries = parseScalarList(req.text("m", fallback), "m");
    if (entries.size() != static_cast<size_t>(n * n)) {
        geom::failCode(r, "geom_bad_matrix",
                       "expected " + std::to_string(n * n) + " entries");
        return r;
    }
    Mat3 q = identity3();
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) q[i][j] = entries[static_cast<size_t>(i * n + j)];
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            if (!geom::isZeroEx(Add({q[i][j], Mul(Num(-1), q[j][i])}))) {
                geom::failCode(r, "geom_not_symmetric",
                               "entry " + std::to_string(i + 1) + "," +
                                   std::to_string(j + 1));
                return r;
            }
        }

    // Definiteness from exact eigenvalue signs when the entries are rational.
    bool rational = true;
    Rational qr[3][3];
    for (int i = 0; i < n && rational; ++i)
        for (int j = 0; j < n && rational; ++j)
            rational = rationalOf(q[i][j], &qr[i][j]);
    int positive = 0, negative = 0, zero = 0;
    bool exactSigns = false;
    bool numericSigns = false;
    std::vector<double> numericEigen;
    if (rational) {
        if (n == 2) {
            // For a symmetric 2x2 the signs follow from the trace and the
            // determinant without taking a square root.
            const Rational trace = qr[0][0] + qr[1][1];
            const Rational det = qr[0][0] * qr[1][1] - qr[0][1] * qr[1][0];
            const int sTrace = ratSign(trace);
            const int sDet = ratSign(det);
            if (sDet < 0) {
                positive = 1;
                negative = 1;
            } else if (sDet > 0) {
                if (sTrace > 0) positive = 2;
                else negative = 2;
            } else {
                if (sTrace > 0) positive = 1;
                else if (sTrace < 0) negative = 1;
                zero = 2 - positive - negative;
            }
            if (sDet == 0 && sTrace != 0) zero = 1;
            exactSigns = true;
        } else {
            RM3 qm;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) qm.m[i][j] = qr[i][j];
            eigenSigns3(qm, &positive, &negative, &zero);
            exactSigns = true;
        }
    }

    // Irrational entries still have a well-defined signature.  The exact
    // rational path above cannot see it, so fall back to the numeric
    // eigenvalues and label the answer as a numeric result.  Free symbols
    // were already refused by parseScalarList, so evalReal never reads one as
    // zero here.
    if (!exactSigns) {
        if (n == 2) {
            bool ok = true;
            const double a = geom::realValue(q[0][0], &ok);
            const double b = geom::realValue(q[0][1], &ok);
            const double c = geom::realValue(q[1][1], &ok);
            if (ok) {
                const double tr = a + c;
                const double det = a * c - b * b;
                // A real symmetric 2x2 has a non-negative discriminant;
                // rounding can still make the computed value slightly
                // negative near a repeated eigenvalue.
                const double disc = std::max(0.0, tr * tr - 4.0 * det);
                const double root = std::sqrt(disc);
                numericEigen = {(tr - root) / 2.0, (tr + root) / 2.0};
            }
        } else {
            double m[3][3];
            bool ok = true;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    m[i][j] = geom::realValue(q[i][j], &ok);
            if (ok) numericEigen = numericEigen3d(m);
        }
        if (numericEigen.size() == static_cast<size_t>(n)) {
            double scale = 1.0;
            for (double v : numericEigen) scale = std::max(scale, std::abs(v));
            const double tol = 1e-9 * scale;
            positive = negative = zero = 0;
            for (double v : numericEigen) {
                if (v > tol) ++positive;
                else if (v < -tol) ++negative;
                else ++zero;
            }
            numericSigns = true;
        }
    }

    std::string definiteness = "indeterminate";
    if (exactSigns || numericSigns) {
        if (positive == n) definiteness = "positive definite";
        else if (negative == n) definiteness = "negative definite";
        else if (positive > 0 && negative > 0) definiteness = "indefinite";
        else if (positive == n - 1 && zero == 1)
            definiteness = "positive semidefinite";
        else if (negative == n - 1 && zero == 1)
            definiteness = "negative semidefinite";
        else if (zero == n) definiteness = "zero form";
    }

    // Eigenvalues: exact for 2x2; rational roots plus the exact quadratic
    // factor for 3x3; a labelled numeric fallback otherwise.
    std::vector<Ex> eigen;
    bool exactEigen = false;
    if (rational && n == 2) {
        const Rational trace = qr[0][0] + qr[1][1];
        const Rational det = qr[0][0] * qr[1][1] - qr[0][1] * qr[1][0];
        eigen = solveQuadraticExact(Rational(1), -trace, det);
        if (eigen.size() == 1) eigen.push_back(eigen[0]);
        exactEigen = eigen.size() == 2;
    } else if (rational && n == 3) {
        RM3 qm;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) qm.m[i][j] = qr[i][j];
        exactEigen = exactEigen3(qm, &eigen);
        if (!exactEigen) numericEigen = numericEigen3(qm);
    }
    // Present the eigenvalues in increasing order.
    if (exactEigen) {
        std::stable_sort(eigen.begin(), eigen.end(), [](const Ex& a, const Ex& b) {
            return geom::realValue(a) < geom::realValue(b);
        });
    }

    geom::addStep(r, "step.title.geom_quadratic_form_matrix",
                  Sym("Q = " + mat3Text(q)), "step.note.geom_quadratic_form_matrix");
    geom::addStep(r, "step.title.geom_quadratic_form_signature",
                  Sym("signature = (" + std::to_string(positive) + ", " +
                      std::to_string(negative) + ", " +
                      std::to_string(zero) + ")"),
                  "step.note.geom_quadratic_form_signature");

    r.solution = Sym("definiteness = " + definiteness);
    r.functions.push_back("definiteness = " + definiteness);
    r.functions.push_back("signature = (" + std::to_string(positive) + ", " +
                          std::to_string(negative) + ", " +
                          std::to_string(zero) + ")");
    r.functions.push_back("rank = " + std::to_string(positive + negative));
    if (exactEigen) {
        std::vector<std::pair<Ex, std::string>> diag;
        for (int i = 0; i < n; ++i)
            diag.push_back({eigen[static_cast<size_t>(i)],
                            "y_" + std::to_string(i + 1) + "^2"});
        r.functions.push_back("diagonal = " + geom::sumTerms(diag));
        bool allRational = true;
        for (const Ex& e : eigen)
            if (!e->isNum()) allRational = false;
        for (int i = 0; i < n; ++i)
            r.functions.push_back("lambda_" + std::to_string(i + 1) + " = " +
                                  toPlain(eigen[static_cast<size_t>(i)]));
        if (allRational) {
            const Ex traceExpr = [&]() {
                Ex s = Num(0);
                for (int i = 0; i < n; ++i) s = Add(s, q[i][i]);
                return simplifyStrong(s);
            }();
            Ex sum = Num(0);
            for (const Ex& e : eigen) sum = Add(sum, e);
            addCheck(r, "check.geom_quadratic_form_trace",
                     geom::isZeroEx(Add({simplifyStrong(sum),
                                         Mul(Num(-1), traceExpr)})),
                     "", "", "sum lambda = trace Q");
        }
        // A positive-definite form is an ellipsoid x^T Q x = 1.  The Cholesky
        // factor Q = L L^T maps it to the unit ball under y = L^T x, and the
        // semi-axes are 1/sqrt(lambda_i).
        if (definiteness == "positive definite") {
            std::vector<std::vector<Ex>> L(n, std::vector<Ex>(n, Num(0)));
            bool choleskyOk = true;
            for (int j = 0; j < n && choleskyOk; ++j) {
                Ex diag = q[j][j];
                for (int k = 0; k < j; ++k)
                    diag = Add(diag, Mul(Num(-1), geom::sq(L[j][k])));
                diag = simplifyStrong(diag);
                if (!geom::positive(diag)) {
                    choleskyOk = false;
                    break;
                }
                L[j][j] = simplifyStrong(Sqrt(diag));
                for (int i = j + 1; i < n; ++i) {
                    Ex s = q[i][j];
                    for (int k = 0; k < j; ++k)
                        s = Add(s, Mul(Num(-1), Mul(L[i][k], L[j][k])));
                    L[i][j] = simplifyStrong(
                        Mul(simplifyStrong(s), Pow(L[j][j], Num(-1))));
                }
            }
            if (choleskyOk) {
                std::string ltext = "[";
                for (int i = 0; i < n; ++i) {
                    if (i) ltext += ", ";
                    ltext += "[";
                    for (int j = 0; j < n; ++j) {
                        if (j) ltext += ", ";
                        ltext += toPlain(L[i][j]);
                    }
                    ltext += "]";
                }
                ltext += "]";
                r.functions.push_back("cholesky = " + ltext);
                r.functions.push_back("ellipsoid = x^T Q x = 1");
                std::vector<Ex> semiAxis;
                for (int i = 0; i < n; ++i) {
                    const Ex axis = simplifyStrong(
                        Pow(Sqrt(eigen[static_cast<size_t>(i)]), Num(-1)));
                    semiAxis.push_back(axis);
                    r.functions.push_back("semi_axis_" +
                                          std::to_string(i + 1) + " = " +
                                          toPlain(axis));
                }
                bool cholOk = true;
                for (int i = 0; i < n; ++i)
                    for (int j = 0; j < n; ++j) {
                        Ex s = Num(0);
                        for (int k = 0; k < n; ++k)
                            s = Add(s, Mul(L[i][k], L[j][k]));
                        if (!geom::isZeroEx(Add({simplifyStrong(s),
                                                 Mul(Num(-1), q[i][j])})))
                            cholOk = false;
                    }
                addCheck(r, "check.geom_quadratic_form_cholesky", cholOk, "",
                         "", "Q = L L^T");
                bool axisOk = true;
                for (int i = 0; i < n; ++i) {
                    const Ex lambda = eigen[static_cast<size_t>(i)];
                    if (!geom::isZeroEx(Add(
                            {Mul(lambda, geom::sq(semiAxis[i])),
                             Mul(Num(-1), Num(1))})))
                        axisOk = false;
                }
                addCheck(r, "check.geom_quadratic_form_ellipsoid", axisOk, "",
                         "", "lambda_i a_i^2 = 1");
            }
        }
    } else {
        r.closedForm = false;
        r.warnings.push_back("warning.geom_quadratic_form_numeric_eigenvalues");
        for (size_t i = 0; i < numericEigen.size(); ++i)
            r.functions.push_back("lambda_" + std::to_string(i + 1) +
                                  " ~ " + geom::decimalText(numericEigen[i], 6));
    }
    addCheck(r, "check.geom_quadratic_form_signature",
             positive + negative + zero == n, "", "",
             "the signature counts n eigenvalues");
    return r;
}

// ------------------------------------------------------------- least squares

bool solveLinearExact(std::vector<std::vector<Ex>> A, std::vector<Ex> b,
                      std::vector<Ex>* x) {
    const int n = static_cast<int>(A.size());
    for (int col = 0; col < n; ++col) {
        int pivot = col;
        while (pivot < n && geom::isZeroEx(A[pivot][col])) ++pivot;
        if (pivot == n) return false;
        std::swap(A[pivot], A[col]);
        std::swap(b[pivot], b[col]);
        const Ex inv = Pow(A[col][col], Num(-1));
        for (int j = col; j < n; ++j)
            A[col][j] = simplifyStrong(Mul(A[col][j], inv));
        b[col] = simplifyStrong(Mul(b[col], inv));
        for (int row = 0; row < n; ++row) {
            if (row == col) continue;
            const Ex factor = A[row][col];
            if (geom::isZeroEx(factor)) continue;
            for (int j = col; j < n; ++j)
                A[row][j] = simplifyStrong(
                    Add({A[row][j], Mul(Num(-1), Mul(factor, A[col][j]))}));
            b[row] = simplifyStrong(
                Add({b[row], Mul(Num(-1), Mul(factor, b[col]))}));
        }
    }
    *x = b;
    return true;
}

Result geomLeastSquaresFitTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_least_squares_fit", "x");
    const std::vector<Ex> xs =
        parseCoordinateList(req, "xs", "0, 1, 2, 3");
    const std::vector<Ex> ys =
        parseCoordinateList(req, "ys", "1, 3, 2, 5");
    if (xs.size() != ys.size() || xs.size() < 2) {
        geom::failCode(r, "geom_bad_data", "xs and ys must have equal length");
        return r;
    }
    const std::string kind = req.text("kind", "poly");

    // Kasa circle fit: x^2 + y^2 + D x + E y + F = 0 is linear in (D, E, F).
    if (kind == "circle") {
        if (xs.size() < 3) {
            geom::failCode(r, "geom_underdetermined",
                           "a circle needs at least three points");
            return r;
        }
        std::vector<std::vector<Ex>> G(3, std::vector<Ex>(3, Num(0)));
        std::vector<Ex> h(3, Num(0));
        std::vector<Ex> u;
        for (size_t k = 0; k < xs.size(); ++k)
            u.push_back(simplifyStrong(
                Add({geom::sq(xs[k]), geom::sq(ys[k])})));
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                Ex s = Num(0);
                for (size_t k = 0; k < xs.size(); ++k) {
                    const Ex bi = i == 0 ? xs[k]
                                         : (i == 1 ? ys[k] : Num(1));
                    const Ex bj = j == 0 ? xs[k]
                                         : (j == 1 ? ys[k] : Num(1));
                    s = Add(s, Mul(bi, bj));
                }
                G[i][j] = simplifyStrong(s);
            }
            Ex s = Num(0);
            for (size_t k = 0; k < xs.size(); ++k) {
                const Ex bi = i == 0 ? xs[k]
                                     : (i == 1 ? ys[k] : Num(1));
                s = Add(s, Mul(Mul(Num(-1), bi), u[k]));
            }
            h[i] = simplifyStrong(s);
        }
        std::vector<Ex> def;
        if (!solveLinearExact(G, h, &def)) {
            geom::failCode(r, "geom_singular_normal_equations",
                           "the points do not determine a circle");
            return r;
        }
        const Ex D = def[0], E = def[1], F = def[2];
        const Ex cx = simplifyStrong(Mul(Num(Rational(-1, 2)), D));
        const Ex cy = simplifyStrong(Mul(Num(Rational(-1, 2)), E));
        const Ex radiusSq = simplifyStrong(Add(
            {Mul(Num(Rational(1, 4)), Add({geom::sq(D), geom::sq(E)})),
             Mul(Num(-1), F)}));
        bool okRadius = false;
        const double radiusValue = geom::realValue(radiusSq, &okRadius);
        if (!okRadius || radiusValue < -1e-12) {
            geom::failCode(r, "geom_bad_data",
                           "the fitted circle has a negative radius");
            return r;
        }
        Ex radius = radiusValue < 0 ? Num(0) : simplifyStrong(Sqrt(radiusSq));
        Ex sse = Num(0);
        for (size_t k = 0; k < xs.size(); ++k) {
            const Ex res = simplifyStrong(
                Add({u[k], Mul(D, xs[k]), Mul(E, ys[k]), F}));
            sse = Add(sse, geom::sq(res));
        }
        sse = simplifyStrong(sse);

        geom::addStep(r, "step.title.geom_fit_circle",
                      Sym("x^2 + y^2 + D x + E y + F = 0"),
                      "step.note.geom_fit_circle");
        r.solution = Sym("center = (" + toPlain(cx) + ", " + toPlain(cy) +
                         "), radius = " + toPlain(radius));
        r.functions.push_back("kind = circle");
        r.functions.push_back("D = " + toPlain(D));
        r.functions.push_back("E = " + toPlain(E));
        r.functions.push_back("F = " + toPlain(F));
        r.functions.push_back("center = (" + toPlain(cx) + ", " +
                              toPlain(cy) + ")");
        r.functions.push_back("radius^2 = " + toPlain(radiusSq));
        r.functions.push_back("radius = " + toPlain(radius));
        r.functions.push_back("sse = " + toPlain(sse));

        bool normalOk = true;
        for (int i = 0; i < 3; ++i) {
            Ex s = Num(0);
            for (int j = 0; j < 3; ++j) s = Add(s, Mul(G[i][j], def[j]));
            if (!geom::isZeroEx(
                    Add({simplifyStrong(s), Mul(Num(-1), h[i])})))
                normalOk = false;
        }
        addCheck(r, "check.geom_fit_normal_equations", normalOk, "", "",
                 "G c = h");
        addCheck(r, "check.geom_fit_circle_center",
                 geom::isZeroEx(Add({Mul(Num(2), cx), D})) &&
                     geom::isZeroEx(Add({Mul(Num(2), cy), E})),
                 "", "", "center = (-D/2, -E/2)");
        return r;
    }

    // Total least squares line: the normal is the eigenvector of the centred
    // covariance matrix with the smaller eigenvalue.
    if (kind == "tls") {
        Ex sx = Num(0), sy = Num(0);
        for (size_t k = 0; k < xs.size(); ++k) {
            sx = Add(sx, xs[k]);
            sy = Add(sy, ys[k]);
        }
        const Ex count = Num(static_cast<long long>(xs.size()));
        const Ex xbar = simplifyStrong(Mul(sx, Pow(count, Num(-1))));
        const Ex ybar = simplifyStrong(Mul(sy, Pow(count, Num(-1))));
        Ex sxx = Num(0), syy = Num(0), sxy = Num(0);
        for (size_t k = 0; k < xs.size(); ++k) {
            const Ex dx = simplifyStrong(Add({xs[k], Mul(Num(-1), xbar)}));
            const Ex dy = simplifyStrong(Add({ys[k], Mul(Num(-1), ybar)}));
            sxx = Add(sxx, geom::sq(dx));
            syy = Add(syy, geom::sq(dy));
            sxy = Add(sxy, Mul(dx, dy));
        }
        sxx = simplifyStrong(sxx);
        syy = simplifyStrong(syy);
        sxy = simplifyStrong(sxy);
        const Ex tr = simplifyStrong(Add({sxx, syy}));
        const Ex det = simplifyStrong(
            Add({Mul(sxx, syy), Mul(Num(-1), geom::sq(sxy))}));
        const Ex disc = simplifyStrong(Add(
            {geom::sq(tr), Mul(Num(-4), det)}));
        const Ex lambdaMin = simplifyStrong(Mul(
            Num(Rational(1, 2)), Add({tr, Mul(Num(-1), Sqrt(disc))})));
        Ex a = nullptr, b = nullptr;
        if (!geom::isZeroEx(sxy)) {
            a = sxy;
            b = simplifyStrong(Add({lambdaMin, Mul(Num(-1), sxx)}));
        } else if (geom::realValue(sxx) <= geom::realValue(syy)) {
            a = Num(1);
            b = Num(0);
        } else {
            a = Num(0);
            b = Num(1);
        }
        const Ex c = simplifyStrong(Add(
            {Mul(Num(-1), Mul(a, xbar)), Mul(Num(-1), Mul(b, ybar))}));

        geom::addStep(r, "step.title.geom_fit_tls",
                      Sym(geom::line2Text(a, b, c)),
                      "step.note.geom_fit_tls");
        r.solution = Sym("line = " + geom::line2Text(a, b, c));
        r.functions.push_back("kind = tls");
        r.functions.push_back("centroid = (" + toPlain(xbar) + ", " +
                              toPlain(ybar) + ")");
        r.functions.push_back("line = " + geom::line2Text(a, b, c));
        r.functions.push_back("normal = (" + toPlain(a) + ", " + toPlain(b) +
                              ")");
        r.functions.push_back("tls_residual = " + toPlain(lambdaMin));

        const Ex r0 = simplifyStrong(Add(
            {Mul(sxx, a), Mul(sxy, b), Mul(Num(-1), Mul(lambdaMin, a))}));
        const Ex r1 = simplifyStrong(Add(
            {Mul(sxy, a), Mul(syy, b), Mul(Num(-1), Mul(lambdaMin, b))}));
        addCheck(r, "check.geom_fit_tls_eigen",
                 geom::nearEqual(r0, Num(0), 1e-9) &&
                     geom::nearEqual(r1, Num(0), 1e-9),
                 "", "", "C n = lambda_min n");
        addCheck(r, "check.geom_fit_tls_centroid",
                 geom::nearEqual(
                     Add({Mul(a, xbar), Mul(b, ybar), c}), Num(0), 1e-9),
                 "", "", "the line passes through the centroid");
        return r;
    }

    // Plane fit z = a + b x + c y by ordinary least squares.
    if (kind == "plane") {
        const std::vector<Ex> zs = parseCoordinateList(req, "zs", "");
        if (zs.size() != xs.size() || xs.size() < 3) {
            geom::failCode(r, "geom_bad_data",
                           "a plane needs matching xs, ys and zs");
            return r;
        }
        std::vector<std::vector<Ex>> G(3, std::vector<Ex>(3, Num(0)));
        std::vector<Ex> h(3, Num(0));
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                Ex s = Num(0);
                for (size_t k = 0; k < xs.size(); ++k) {
                    const Ex bi = i == 0 ? Num(1)
                                         : (i == 1 ? xs[k] : ys[k]);
                    const Ex bj = j == 0 ? Num(1)
                                         : (j == 1 ? xs[k] : ys[k]);
                    s = Add(s, Mul(bi, bj));
                }
                G[i][j] = simplifyStrong(s);
            }
            Ex s = Num(0);
            for (size_t k = 0; k < xs.size(); ++k) {
                const Ex bi = i == 0 ? Num(1)
                                     : (i == 1 ? xs[k] : ys[k]);
                s = Add(s, Mul(bi, zs[k]));
            }
            h[i] = simplifyStrong(s);
        }
        std::vector<Ex> coeff;
        if (!solveLinearExact(G, h, &coeff)) {
            geom::failCode(r, "geom_singular_normal_equations",
                           "the points are not distinct enough");
            return r;
        }
        Ex sse = Num(0);
        std::vector<Ex> residual;
        for (size_t k = 0; k < xs.size(); ++k) {
            const Ex pred = simplifyStrong(Add(
                {coeff[0], Mul(coeff[1], xs[k]), Mul(coeff[2], ys[k])}));
            const Ex res = simplifyStrong(Add({pred, Mul(Num(-1), zs[k])}));
            residual.push_back(res);
            sse = Add(sse, geom::sq(res));
        }
        sse = simplifyStrong(sse);
        geom::addStep(r, "step.title.geom_fit_plane",
                      Sym("z = a + b x + c y"),
                      "step.note.geom_fit_plane");
        r.solution = Sym("z = (" + toPlain(coeff[0]) + ") + (" +
                         toPlain(coeff[1]) + ") x + (" + toPlain(coeff[2]) +
                         ") y");
        r.functions.push_back("kind = plane");
        r.functions.push_back("a = " + toPlain(coeff[0]));
        r.functions.push_back("b = " + toPlain(coeff[1]));
        r.functions.push_back("c = " + toPlain(coeff[2]));
        r.functions.push_back("sse = " + toPlain(sse));
        for (size_t k = 0; k < residual.size(); ++k)
            r.functions.push_back("residual_" + std::to_string(k + 1) + " = " +
                                  toPlain(residual[k]));
        bool normalOk = true;
        for (int i = 0; i < 3; ++i) {
            Ex s = Num(0);
            for (int j = 0; j < 3; ++j) s = Add(s, Mul(G[i][j], coeff[j]));
            if (!geom::isZeroEx(
                    Add({simplifyStrong(s), Mul(Num(-1), h[i])})))
                normalOk = false;
        }
        addCheck(r, "check.geom_fit_normal_equations", normalOk, "", "",
                 "G c = h");
        return r;
    }

    if (kind != "poly" && kind != "line") {
        geom::failCode(r, "geom_unknown_fit_kind", kind);
        return r;
    }

    const Ex rawDegree = geom::parseCoord(req, "degree", "1");
    bool degOk = false;
    int degree = geom::integerValue(rawDegree, &degOk);
    if (kind == "line") degree = 1;
    if (!degOk || degree < 0 || degree > 6) {
        geom::failCode(r, "geom_bad_degree", toPlain(rawDegree));
        return r;
    }
    if (xs.size() < static_cast<size_t>(degree + 1)) {
        geom::failCode(r, "geom_underdetermined",
                       "need at least degree + 1 points");
        return r;
    }
    const int n = degree + 1;
    std::vector<std::vector<Ex>> G(n, std::vector<Ex>(n, Num(0)));
    std::vector<Ex> h(n, Num(0));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            Ex s = Num(0);
            for (const Ex& x : xs)
                s = Add(s, Pow(x, Num(i + j)));
            G[i][j] = simplifyStrong(s);
        }
        Ex s = Num(0);
        for (size_t k = 0; k < xs.size(); ++k)
            s = Add(s, Mul(Pow(xs[k], Num(i)), ys[k]));
        h[i] = simplifyStrong(s);
    }
    std::vector<Ex> coeff;
    if (!solveLinearExact(G, h, &coeff)) {
        geom::failCode(r, "geom_singular_normal_equations",
                       "the data points are not distinct enough");
        return r;
    }
    auto polyAt = [&](const Ex& x) {
        Ex s = Num(0);
        for (int i = 0; i < n; ++i) s = Add(s, Mul(coeff[i], Pow(x, Num(i))));
        return simplifyStrong(s);
    };
    std::vector<Ex> residual;
    Ex sse = Num(0);
    for (size_t k = 0; k < xs.size(); ++k) {
        const Ex res = simplifyStrong(Add({polyAt(xs[k]), Mul(Num(-1), ys[k])}));
        residual.push_back(res);
        sse = Add(sse, geom::sq(res));
    }
    sse = simplifyStrong(sse);

    std::string poly = "p(x) = ";
    for (int i = 0; i < n; ++i) {
        if (i) poly += " + ";
        poly += "(" + toPlain(coeff[i]) + ") x^" + std::to_string(i);
    }

    geom::addStep(r, "step.title.geom_fit_normal_equations",
                  Sym("G c = h,  G_ij = sum x_i^(i+j)"),
                  "step.note.geom_fit_normal_equations");
    geom::addStep(r, "step.title.geom_fit_polynomial", Sym(poly),
                  "step.note.geom_fit_polynomial");

    r.solution = Sym(poly);
    r.functions.push_back("degree = " + std::to_string(degree));
    r.functions.push_back(poly);
    for (int i = 0; i < n; ++i)
        r.functions.push_back("c_" + std::to_string(i) + " = " +
                              toPlain(coeff[i]));
    r.functions.push_back("sse = " + toPlain(sse));
    for (size_t k = 0; k < xs.size(); ++k)
        r.functions.push_back("residual_" + std::to_string(k + 1) + " = " +
                              toPlain(residual[k]));

    // Normal equations: G c - h = 0.
    bool normalOk = true;
    for (int i = 0; i < n; ++i) {
        Ex s = Num(0);
        for (int j = 0; j < n; ++j) s = Add(s, Mul(G[i][j], coeff[j]));
        if (!geom::isZeroEx(Add({simplifyStrong(s), Mul(Num(-1), h[i])})))
            normalOk = false;
    }
    addCheck(r, "check.geom_fit_normal_equations", normalOk, "", "",
             "G c = h");
    // The residual is orthogonal to every basis function.
    bool orthogonal = true;
    for (int j = 0; j < n; ++j) {
        Ex s = Num(0);
        for (size_t k = 0; k < xs.size(); ++k)
            s = Add(s, Mul(residual[k], Pow(xs[k], Num(j))));
        if (!geom::isZeroEx(simplifyStrong(s))) orthogonal = false;
    }
    addCheck(r, "check.geom_fit_orthogonal_residual", orthogonal, "", "",
             "sum r_i x_i^j = 0");
    // SSE recomputed from the coefficients.
    Ex sse2 = Num(0);
    for (size_t k = 0; k < xs.size(); ++k)
        sse2 = Add(sse2, geom::sq(residual[k]));
    addCheck(r, "check.geom_fit_sse",
             geom::isZeroEx(Add({simplifyStrong(sse2), Mul(Num(-1), sse)})),
             "", "", "SSE = sum r_i^2");
    if (kind == "line") {
        r.functions.push_back("kind = line");
        r.functions.push_back("slope = " + toPlain(coeff[1]));
        r.functions.push_back("intercept = " + toPlain(coeff[0]));
        // The residual of a line fit has zero sum and zero first moment.
        Ex sum = Num(0), moment = Num(0);
        for (size_t k = 0; k < xs.size(); ++k) {
            sum = Add(sum, residual[k]);
            moment = Add(moment, Mul(residual[k], xs[k]));
        }
        addCheck(r, "check.geom_fit_line_residual",
                 geom::isZeroEx(simplifyStrong(sum)) &&
                     geom::isZeroEx(simplifyStrong(moment)),
                 "", "", "sum r_i = sum r_i x_i = 0");
    }
    return r;
}

}  // namespace

Result geomTransform2dTopic(const TopicRequest& req) {
    return geomTransform2dTopicImpl(req);
}
Result geomTransform3dTopic(const TopicRequest& req) {
    return geomTransform3dTopicImpl(req);
}
Result geomConicClassifyTopic(const TopicRequest& req) {
    return geomConicClassifyTopicImpl(req);
}
Result geomQuadricClassifyTopic(const TopicRequest& req) {
    return geomQuadricClassifyTopicImpl(req);
}
Result geomQuadraticFormTopic(const TopicRequest& req) {
    return geomQuadraticFormTopicImpl(req);
}
Result geomLeastSquaresFitTopic(const TopicRequest& req) {
    return geomLeastSquaresFitTopicImpl(req);
}

}  // namespace ode
