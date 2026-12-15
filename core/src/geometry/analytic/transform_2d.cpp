// Infinit Lab — linear-algebra, conic, quadric and least-squares geometry: transform_2d implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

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

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
