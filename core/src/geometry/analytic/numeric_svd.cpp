// infinit — linear-algebra, conic, quadric and least-squares geometry: numeric_svd implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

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
    double scale = 0.0;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            scale = std::max(scale, std::fabs(input.m[i][j]));
    if (!(scale > 0.0) || !std::isfinite(scale)) {
        for (int i = 0; i < 3; ++i) values[i] = 0.0;
        *vectors = v;
        return;
    }
    const double offTol = 1e-16 * scale;
    const double pivotTol = 1e-18 * scale;
    for (int sweep = 0; sweep < 64; ++sweep) {
        const double off = std::fabs(a.m[0][1]) + std::fabs(a.m[0][2]) +
                           std::fabs(a.m[1][2]);
        if (off <= offTol) break;
        for (int p = 0; p < 2; ++p) {
            for (int q = p + 1; q < 3; ++q) {
                if (std::fabs(a.m[p][q]) <= pivotTol) continue;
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

std::string mat3dText(const Mat3d& m, int digits) {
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
    double mScale = 0.0;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            mScale = std::max(mScale, std::fabs(m.m[i][j]));
    if (!(mScale > 0.0) || !std::isfinite(mScale)) {
        for (int i = 0; i < 3; ++i) sigma[i] = 0.0;
        *u = identity3d();
        *v = identity3d();
        double error = 0.0;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                error = std::max(error, std::fabs(m.m[i][j]));
        return error;
    }
    Mat3d nrm{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            nrm.m[i][j] = m.m[i][j] / mScale;
    Mat3d mtm{};
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            double s = 0.0;
            for (int k = 0; k < 3; ++k) s += nrm.m[k][i] * nrm.m[k][j];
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
    double sigmaNorm[3] = {0.0, 0.0, 0.0};
    for (int i = 0; i < 3; ++i) {
        const int src = order[i];
        sigmaNorm[i] = std::sqrt(std::max(0.0, values[src]));
        sigma[i] = sigmaNorm[i] * mScale;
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
    const double rankTol = 1e-12 * sigmaNorm[0];
    for (int i = 0; i < 3; ++i) {
        if (sigmaNorm[i] > rankTol) {
            for (int k = 0; k < 3; ++k) {
                double s = 0.0;
                for (int j = 0; j < 3; ++j) s += nrm.m[k][j] * v->m[j][i];
                uu.m[k][i] = s / sigmaNorm[i];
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

// Exact rational arithmetic cannot represent very large stretches such as
// diag(1e10, 2e10, 3e10): the determinant alone exceeds int64.  A transform
// whose exact evaluation overflows still has a well-defined numeric answer,
// so report that answer with scale-relative checks instead of failing the
// whole topic.
Result geomTransform3dNumericResult(const TopicRequest& req,
                                    const std::string& kind,
                                    const Transform3& t, const Ex& px,
                                    const Ex& py, const Ex& pz) {
    Result r;
    geom::baseId(r, "geom_transform_3d", "x");

    auto valueOf = [](const Ex& e, double* out) {
        bool ok = false;
        const double value = geom::realValue(e, &ok);
        if (!ok || !std::isfinite(value)) return false;
        *out = value;
        return true;
    };

    double m[3][3]{};
    bool ok = true;
    for (int i = 0; i < 3 && ok; ++i)
        for (int j = 0; j < 3 && ok; ++j)
            ok = valueOf(t.m[i][j], &m[i][j]);
    double tx = 0.0, ty = 0.0, tz = 0.0;
    double p[3] = {0.0, 0.0, 0.0};
    ok = ok && valueOf(t.tx, &tx) && valueOf(t.ty, &ty) &&
         valueOf(t.tz, &tz) && valueOf(px, &p[0]) &&
         valueOf(py, &p[1]) && valueOf(pz, &p[2]);
    if (!ok) {
        geom::failCode(r, "geom_transform_numeric_failure",
                       "non-finite transform entry");
        return r;
    }

    double mScale = 0.0;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            mScale = std::max(mScale, std::fabs(m[i][j]));
    const double trans[3] = {tx, ty, tz};
    const double detN =
        m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) -
        m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
        m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);

    auto dec = [](double value) { return geom::decimalText(value, 6); };
    auto point = [&](const double v[3]) {
        return "(" + dec(v[0]) + ", " + dec(v[1]) + ", " + dec(v[2]) + ")";
    };
    double origin[3] = {tx, ty, tz};
    double imagePoint[3]{};
    double imageBasis[3][3]{};
    for (int row = 0; row < 3; ++row) {
        imagePoint[row] = trans[row];
        for (int col = 0; col < 3; ++col) {
            imagePoint[row] += m[row][col] * p[col];
            imageBasis[col][row] = m[row][col] + trans[row];
        }
    }

    r.solution = Sym("det ~ " + dec(detN));
    r.functions.push_back("kind = " + kind);
    r.functions.push_back("matrix = " + mat3Text(t.m));
    r.functions.push_back(
        "homogeneous = [[" + toPlain(t.m[0][0]) + ", " +
        toPlain(t.m[0][1]) + ", " + toPlain(t.m[0][2]) + ", " +
        toPlain(t.tx) + "], [" + toPlain(t.m[1][0]) + ", " +
        toPlain(t.m[1][1]) + ", " + toPlain(t.m[1][2]) + ", " +
        toPlain(t.ty) + "], [" + toPlain(t.m[2][0]) + ", " +
        toPlain(t.m[2][1]) + ", " + toPlain(t.m[2][2]) + ", " +
        toPlain(t.tz) + "], [0, 0, 0, 1]]");
    r.functions.push_back("det ~ " + dec(detN));
    r.functions.push_back("transpose = " + mat3dText(
        Mat3d{{{m[0][0], m[1][0], m[2][0]},
               {m[0][1], m[1][1], m[2][1]},
               {m[0][2], m[1][2], m[2][2]}}}, 6));
    r.functions.push_back("image_e1 = " + point(imageBasis[0]));
    r.functions.push_back("image_e2 = " + point(imageBasis[1]));
    r.functions.push_back("image_e3 = " + point(imageBasis[2]));
    r.functions.push_back("image_origin = " + point(origin));
    r.functions.push_back("image_point = " + point(imagePoint));

    Mat3d mnum{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) mnum.m[i][j] = m[i][j];
    double sigma[3];
    Mat3d u, v;
    const double error = svd3(mnum, sigma, &u, &v);
    r.functions.push_back("singular_values = (" + dec(sigma[0]) + ", " +
                          dec(sigma[1]) + ", " + dec(sigma[2]) + ")");
    r.functions.push_back("svd_U = " + mat3dText(u, 6));
    r.functions.push_back("svd_V = " + mat3dText(v, 6));
    if (sigma[0] > 0.0 && sigma[2] > 1e-12 * sigma[0])
        r.functions.push_back("svd_condition = " + dec(sigma[0] / sigma[2]));
    addCheck(r, "check.geom_transform3_svd",
             error <= 1e-7 * std::max(1.0, mScale), "", "",
             "M = U diag(sigma) V^T");
    r.warnings.push_back("warning.geom_transform_numeric_svd");
    r.warnings.push_back("warning.geom_transform_numeric_quaternion");
    return r;
}

Result geomTransform3dTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, "geom_transform_3d", "x");
    const std::string kind = req.text("kind", "matrix");
    Transform3 t{identity3(), Num(0), Num(0), Num(0)};

    if (kind == "matrix") {
        const std::string raw = req.listText("m", "1 0 0; 0 1 0; 0 0 1");
        t.m = parseMatrix3(raw);
        const std::vector<Ex> all = parseScalarList(raw, "m");
        if (all.size() == 12) {
            t.tx = all[3];
            t.ty = all[7];
            t.tz = all[11];
        } else if (all.size() == 16) {
            if (!geom::isZeroEx(all[12]) || !geom::isZeroEx(all[13]) ||
                !geom::isZeroEx(all[14]) ||
                !geom::isZeroEx(Add({all[15], Num(-1)})))
                throw EngineError(
                    "geom_bad_matrix",
                    "the last row of a homogeneous 4x4 matrix must be [0, 0, 0, 1]",
                    "m");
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
    try {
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
    if (quat && qw < 0.0) {
        qw = -qw;
        qxi = -qxi;
        qyi = -qyi;
        qzi = -qzi;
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
        const double sinHalf = std::sqrt(qxi * qxi + qyi * qyi + qzi * qzi);
        double ax = 0.0, ay = 0.0, az = 1.0;
        if (sinHalf > 1e-12) {
            ax = qxi / sinHalf;
            ay = qyi / sinHalf;
            az = qzi / sinHalf;
        }
        r.functions.push_back("axis_angle = " + geom::decimalText(angle, 4) +
                              " deg about (" +
                              geom::decimalText(ax, 4) + ", " +
                              geom::decimalText(ay, 4) + ", " +
                              geom::decimalText(az, 4) + ")");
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
            double mScale = 0.0;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    mScale =
                        std::max(mScale, std::fabs(mnum.m[i][j]));
            double sigma[3];
            Mat3d u, v;
            const double error = svd3(mnum, sigma, &u, &v);
            auto dec = [](double x) { return geom::decimalText(x, 6); };
            r.functions.push_back("singular_values = (" + dec(sigma[0]) +
                                  ", " + dec(sigma[1]) + ", " +
                                  dec(sigma[2]) + ")");
            r.functions.push_back("svd_U = " + mat3dText(u));
            r.functions.push_back("svd_V = " + mat3dText(v));
            if (sigma[0] > 0.0 && sigma[2] > 1e-12 * sigma[0])
                r.functions.push_back("svd_condition = " +
                                      dec(sigma[0] / sigma[2]));
            addCheck(r, "check.geom_transform3_svd",
                     error <= 1e-7 * std::max(1.0, mScale), "", "",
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
    } catch (const OverflowError&) {
        return geomTransform3dNumericResult(req, kind, t, px, py, pz);
    }
}

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
