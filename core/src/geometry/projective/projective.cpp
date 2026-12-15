// Infinit Lab — projective and 2D geometry workbenches: projective implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/projective/internal.hpp"

namespace ode {

using namespace geometry_proj_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_proj_detail {

// ---------------------------------------------------------------- projective
std::array<Ex, 3> apply3(const std::array<std::array<Ex, 3>, 3>& m,
                         const std::array<Ex, 3>& v) {
    std::array<Ex, 3> out{};
    for (int i = 0; i < 3; ++i) {
        Ex sum = Num(0);
        for (int j = 0; j < 3; ++j)
            sum = Add({sum, Mul(m[static_cast<size_t>(i)]
                                    [static_cast<size_t>(j)],
                                v[static_cast<size_t>(j)])});
        out[static_cast<size_t>(i)] = simplifyStrong(sum);
    }
    return out;
}

Ex crossRatio(const std::vector<Vec2>& p) {
    const Ex dx = Add({p[2].x, Mul(Num(-1), p[0].x)});
    const Ex dy = Add({p[2].y, Mul(Num(-1), p[0].y)});
    bool ok = false;
    const double ddx = geom::realValue(dx, &ok);
    const double ddy = geom::realValue(dy, &ok);
    const bool useX = std::fabs(ddx) >= std::fabs(ddy);
    auto t = [&](size_t i) { return useX ? p[i].x : p[i].y; };
    const Ex t31 = Add({t(2), Mul(Num(-1), t(0))});
    const Ex t32 = Add({t(2), Mul(Num(-1), t(1))});
    const Ex t41 = Add({t(3), Mul(Num(-1), t(0))});
    const Ex t42 = Add({t(3), Mul(Num(-1), t(1))});
    if (geom::isZeroEx(t32) || geom::isZeroEx(t42))
        throw EngineError("geom_bad_data", "cross ratio needs distinct points");
    return simplifyStrong(
        Mul(Mul(t31, Pow(t32, Num(-1))),
            Pow(Mul(t41, Pow(t42, Num(-1))), Num(-1))));
}

bool collinear(const std::vector<Vec2>& p) {
    if (p.size() < 3) return true;
    const Ex dx = Add({p[1].x, Mul(Num(-1), p[0].x)});
    const Ex dy = Add({p[1].y, Mul(Num(-1), p[0].y)});
    for (size_t i = 2; i < p.size(); ++i) {
        const Ex ex = Add({p[i].x, Mul(Num(-1), p[0].x)});
        const Ex ey = Add({p[i].y, Mul(Num(-1), p[0].y)});
        if (!geom::isZeroEx(geom::det2(dx, dy, ex, ey))) return false;
    }
    return true;
}

Result geomProjective2dTopicImpl(const TopicRequest& req) {
    Result r;
    geom::baseId(r, req.topic, "x");
    const std::string mode = req.text("case", "homography");
    if (mode == "duality") {
        // Polarity with respect to a conic: the polar of P is C P and the
        // pole of l is C^{-1} l.  Symmetrising keeps C^T = C, which is what
        // makes polarity preserve incidence.
        auto conic = parseMatrix3(
            req.listText("conic", "1, 0, 0, 0, 1, 0, 0, 0, -1"), "conic");
        for (int i = 0; i < 3; ++i) {
            for (int j = i; j < 3; ++j) {
                const Ex s = simplifyStrong(Mul(
                    Num(Rational(1, 2)),
                    Add({conic[static_cast<size_t>(i)][static_cast<size_t>(j)],
                         conic[static_cast<size_t>(j)][static_cast<size_t>(i)]})));
                conic[static_cast<size_t>(i)][static_cast<size_t>(j)] = s;
                conic[static_cast<size_t>(j)][static_cast<size_t>(i)] = s;
            }
        }
        const Ex det = simplifyStrong(geom::det3(conic));
        if (geom::isZeroEx(det)) {
            geom::failCode(r, "geom_bad_matrix", "the conic is singular");
            return r;
        }
        const auto inv = inverse3(conic, det);
        std::array<std::array<Ex, 3>, 3> adj{};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                adj[static_cast<size_t>(i)][static_cast<size_t>(j)] =
                    simplifyStrong(Mul(det, inv[static_cast<size_t>(i)]
                                               [static_cast<size_t>(j)]));
        const Vec2 point = parsePoint(req, "p", "1, 1");
        const std::vector<Ex> lineNumbers =
            parseNumbers(req.listText("line", "1, 0, 0"), "line");
        if (lineNumbers.size() != 3) {
            geom::failCode(r, "geom_bad_data",
                           "a line needs three coefficients");
            return r;
        }
        const std::array<Ex, 3> ph{point.x, point.y, Num(1)};
        const std::array<Ex, 3> line{lineNumbers[0], lineNumbers[1],
                                     lineNumbers[2]};
        const std::array<Ex, 3> polar = apply3(conic, ph);
        const std::array<Ex, 3> pole = apply3(inv, line);

        geom::addStep(r, "step.title.geom_projective_duality",
                      Sym("l_P = C P,  P_l = C^{-1} l"),
                      "step.note.geom_projective_duality");

        r.solution = Sym("polar = " +
                         geom::point3Text(polar[0], polar[1], polar[2]));
        r.functions.push_back("case = duality");
        r.functions.push_back("conic = " + mat3Text(conic));
        r.functions.push_back("det_conic = " + toPlain(det));
        r.functions.push_back("dual_conic = " + mat3Text(adj));
        r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
        r.functions.push_back(
            "point_dual_line = " +
            geom::point3Text(ph[0], ph[1], ph[2]));
        r.functions.push_back(
            "line = " + geom::point3Text(line[0], line[1], line[2]));
        r.functions.push_back(
            "line_dual_point = " +
            geom::point3Text(line[0], line[1], line[2]));
        r.functions.push_back(
            "polar = " + geom::point3Text(polar[0], polar[1], polar[2]));
        r.functions.push_back(
            "pole = " + geom::point3Text(pole[0], pole[1], pole[2]));

        const Ex incidence =
            Add({Mul(polar[0], pole[0]), Mul(polar[1], pole[1]),
                 Mul(polar[2], pole[2])});
        const Ex pointLine =
            Add({Mul(line[0], ph[0]), Mul(line[1], ph[1]),
                 Mul(line[2], ph[2])});
        addCheck(r, "check.geom_duality_incidence",
                 geom::isZeroEx(Add({incidence, Mul(Num(-1), pointLine)})), "",
                 "", "(C P) . (C^{-1} l) = P . l");
        bool adjugateOk = true;
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                Ex sum = Num(0);
                for (int k = 0; k < 3; ++k)
                    sum = Add({sum,
                               Mul(adj[static_cast<size_t>(i)]
                                      [static_cast<size_t>(k)],
                                   conic[static_cast<size_t>(k)]
                                        [static_cast<size_t>(j)])});
                const Ex expected =
                    i == j ? det : Num(0);
                if (!geom::isZeroEx(Add({simplifyStrong(sum),
                                         Mul(Num(-1), expected)})))
                    adjugateOk = false;
            }
        }
        addCheck(r, "check.geom_duality_adjugate", adjugateOk, "", "",
                 "C^{*} C = det(C) I");
        addCheck(r, "check.geom_duality_pole",
                 geom::isZeroEx(Add({Mul(conic[0][0], pole[0]),
                                     Mul(conic[0][1], pole[1]),
                                     Mul(conic[0][2], pole[2]),
                                     Mul(Num(-1), line[0])})) &&
                     geom::isZeroEx(Add({Mul(conic[1][0], pole[0]),
                                         Mul(conic[1][1], pole[1]),
                                         Mul(conic[1][2], pole[2]),
                                         Mul(Num(-1), line[1])})) &&
                     geom::isZeroEx(Add({Mul(conic[2][0], pole[0]),
                                         Mul(conic[2][1], pole[1]),
                                         Mul(conic[2][2], pole[2]),
                                         Mul(Num(-1), line[2])})),
                 "", "", "C P_l = l");
        return r;
    }
    if (mode != "homography") {
        geom::failCode(r, "geom_unknown_case", mode);
        return r;
    }
    const std::string givens = req.text("givens", "matrix");
    std::array<std::array<Ex, 3>, 3> h{};
    std::vector<Vec2> givenSrc;
    std::vector<Vec2> givenDst;
    if (givens == "correspondences") {
        givenSrc = parsePoints(req.listText("src", "0,0; 1,0; 1,1; 0,1"), "src");
        givenDst = parsePoints(req.listText("dst", "0,0; 2,0; 3,2; 0,1"), "dst");
        if (givenSrc.size() != 4 || givenDst.size() != 4) {
            geom::failCode(r, "geom_bad_data",
                           "four source and four target points are required");
            return r;
        }
        if (!homographyFromCorrespondences(givenSrc, givenDst, &h)) {
            geom::failCode(r, "geom_degenerate_correspondence",
                           "the four correspondences do not fix a homography");
            return r;
        }
    } else if (givens == "matrix") {
        h = parseMatrix3(req.listText("h", "1, 0, 0, 0, 1, 0, 1, 0, 1"), "h");
    } else {
        geom::failCode(r, "geom_bad_data",
                       "givens must be matrix or correspondences");
        return r;
    }
    const Ex det = simplifyStrong(geom::det3(h));
    if (geom::isZeroEx(det)) {
        geom::failCode(r, "geom_bad_matrix", "the homography is singular");
        return r;
    }
    const auto inv = inverse3(h, det);
    const Vec2 point = parsePoint(req, "p", "0, 1");
    const std::vector<Ex> lineNumbers =
        parseNumbers(req.listText("line", "1, 0, 0"), "line");
    if (lineNumbers.size() != 3) {
        geom::failCode(r, "geom_bad_data", "a line needs three coefficients");
        return r;
    }
    const Ex la = lineNumbers[0], lb = lineNumbers[1], lc = lineNumbers[2];

    geom::addStep(r, "step.title.geom_projective_homography",
                  Sym("P' = H P, l' = H^{-T} l"),
                  "step.note.geom_projective_homography");
    geom::addStep(r, "step.title.geom_projective_cross_ratio",
                  Sym("(P1,P2;P3,P4) = ((t3-t1)/(t3-t2))/((t4-t1)/(t4-t2))"),
                  "step.note.geom_projective_cross_ratio");

    const std::array<Ex, 3> ph{point.x, point.y, Num(1)};
    const std::array<Ex, 3> imageH = apply3(h, ph);
    bool pointFinite = !geom::isZeroEx(imageH[2]);
    Ex imageX = Num(0), imageY = Num(0);
    if (pointFinite) {
        imageX = simplifyStrong(Mul(imageH[0], Pow(imageH[2], Num(-1))));
        imageY = simplifyStrong(Mul(imageH[1], Pow(imageH[2], Num(-1))));
    } else {
        r.warnings.push_back("warning.geom_point_at_infinity");
    }

    // l' = H^{-T} l: multiply the transpose of the inverse by the line.
    const std::array<Ex, 3> line{la, lb, lc};
    std::array<Ex, 3> lineImage{};
    for (int i = 0; i < 3; ++i) {
        Ex sum = Num(0);
        for (int j = 0; j < 3; ++j)
            sum = Add({sum, Mul(inv[static_cast<size_t>(j)]
                                   [static_cast<size_t>(i)],
                               line[static_cast<size_t>(j)])});
        lineImage[static_cast<size_t>(i)] = simplifyStrong(sum);
    }

    const Ex incidenceBefore =
        Add({Mul(la, point.x), Mul(lb, point.y), lc});
    const bool onLine = geom::isZeroEx(incidenceBefore);
    Ex incidenceAfter = Num(0);
    if (pointFinite)
        incidenceAfter = Add({Mul(lineImage[0], imageX),
                              Mul(lineImage[1], imageY), lineImage[2]});
    const bool incidenceOk =
        pointFinite ? geom::isZeroEx(incidenceAfter) == onLine : true;

    // Cross ratio of four collinear points, and its image under H.
    const std::vector<Vec2> points =
        parsePoints(req.text("points", "0,0; 1,0; 2,0; 4,0"), "points");
    if (points.size() != 4) {
        geom::failCode(r, "geom_bad_data",
                       "the cross ratio needs exactly four points");
        return r;
    }
    if (!collinear(points)) {
        geom::failCode(r, "geom_bad_data",
                       "the cross-ratio points must be collinear");
        return r;
    }
    const Ex ratio = crossRatio(points);
    std::vector<Vec2> images;
    bool imagesFinite = true;
    for (const Vec2& p : points) {
        const std::array<Ex, 3> q =
            apply3(h, {p.x, p.y, Num(1)});
        if (geom::isZeroEx(q[2])) {
            imagesFinite = false;
            break;
        }
        images.push_back(
            {simplifyStrong(Mul(q[0], Pow(q[2], Num(-1)))),
             simplifyStrong(Mul(q[1], Pow(q[2], Num(-1))))});
    }
    Ex ratioImage = Num(0);
    bool ratioInvariant = true;
    if (imagesFinite) {
        if (!collinear(images)) {
            ratioInvariant = false;
        } else {
            ratioImage = crossRatio(images);
            ratioInvariant =
                geom::isZeroEx(Add({ratio, Mul(Num(-1), ratioImage)}));
        }
    } else {
        r.warnings.push_back("warning.geom_point_at_infinity");
        ratioInvariant = false;
    }

    r.solution = Sym("point_image = " +
                     (pointFinite ? geom::point2Text(imageX, imageY)
                                  : std::string("at infinity")));
    r.functions.push_back("givens = " + givens);
    r.functions.push_back("H = " + mat3Text(h));
    r.functions.push_back("det = " + toPlain(det));
    r.functions.push_back("inverse = " + mat3Text(inv));
    r.functions.push_back("point = " + geom::point2Text(point.x, point.y));
    r.functions.push_back(
        "point_h = " + geom::point3Text(ph[0], ph[1], ph[2]));
    r.functions.push_back("point_image = " +
                          (pointFinite
                               ? geom::point2Text(imageX, imageY)
                               : std::string("at infinity")));
    r.functions.push_back(
        "point_image_h = " + geom::point3Text(imageH[0], imageH[1],
                                              imageH[2]));
    r.functions.push_back("line = " + geom::line2Text(la, lb, lc));
    r.functions.push_back(
        "line_image = " + geom::line2Text(lineImage[0], lineImage[1],
                                          lineImage[2]));
    r.functions.push_back("incidence = " +
                          std::string(onLine ? "on the line" : "off the line"));
    r.functions.push_back("cross_ratio = " + toPlain(ratio));
    if (imagesFinite)
        r.functions.push_back("cross_ratio_image = " + toPlain(ratioImage));
    else
        r.functions.push_back("cross_ratio_image = at infinity");

    // An independent line check: two points of l must map onto l'.
    bool lineOk = true;
    auto onImageLine = [&](const Vec2& q) {
        const std::array<Ex, 3> hq = apply3(h, {q.x, q.y, Num(1)});
        if (geom::isZeroEx(hq[2])) return true;
        const Ex qx = Mul(hq[0], Pow(hq[2], Num(-1)));
        const Ex qy = Mul(hq[1], Pow(hq[2], Num(-1)));
        return geom::isZeroEx(Add({Mul(lineImage[0], qx),
                                   Mul(lineImage[1], qy), lineImage[2]}));
    };
    if (!geom::isZeroEx(la)) {
        lineOk = lineOk && onImageLine(
                                {Mul(Num(-1), Mul(lc, Pow(la, Num(-1)))),
                                 Num(0)});
        lineOk = lineOk && onImageLine(
                                {Mul(Add({Mul(Num(-1), lb), Mul(Num(-1), lc)}),
                                     Pow(la, Num(-1))),
                                 Num(1)});
    } else if (!geom::isZeroEx(lb)) {
        lineOk = lineOk && onImageLine(
                                {Num(0),
                                 Mul(Num(-1), Mul(lc, Pow(lb, Num(-1))))});
        lineOk = lineOk && onImageLine(
                                {Num(1),
                                 Mul(Add({Mul(Num(-1), la), Mul(Num(-1), lc)}),
                                     Pow(lb, Num(-1)))});
    } else {
        // The line at infinity has no finite points, so the two-point test is
        // vacuous; the image is still computed by H^{-T} l.
        lineOk = true;
    }

    addCheck(r, "check.geom_projective_inverse",
             matrixIsIdentity(h, inv), "", "", "H H^{-1} = I");
    addCheck(r, "check.geom_projective_incidence", incidenceOk, "", "",
             "P on l iff P' on l'");
    addCheck(r, "check.geom_projective_line", lineOk, "", "",
             "images of two points of l lie on l'");
    if (imagesFinite)
        addCheck(r, "check.geom_projective_cross_ratio", ratioInvariant, "",
                 "", "(P1,P2;P3,P4) = (P1',P2';P3',P4')");
    if (givens == "correspondences") {
        bool correspondenceOk = true;
        for (size_t k = 0; k < 4; ++k) {
            const std::array<Ex, 3> q = apply3(
                h, {givenSrc[k].x, givenSrc[k].y, Num(1)});
            const Ex dx = Add({q[0], Mul(Num(-1), Mul(givenDst[k].x, q[2]))});
            const Ex dy = Add({q[1], Mul(Num(-1), Mul(givenDst[k].y, q[2]))});
            if (!geom::isZeroEx(dx) || !geom::isZeroEx(dy)) {
                correspondenceOk = false;
                break;
            }
        }
        addCheck(r, "check.geom_projective_correspondence",
                 correspondenceOk, "", "", "H P_i ~ Q_i for i = 1..4");
    }
    return r;
}

} // namespace geometry_proj_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
