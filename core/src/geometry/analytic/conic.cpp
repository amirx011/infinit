// infinit — linear-algebra, conic, quadric and least-squares geometry: conic implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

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
            if (ok1 && ok2 && l1 * l2 > 0.0 &&
                !geom::isZeroEx(constant)) {
                const double a1 = std::fabs(l1);
                const double a2 = std::fabs(l2);
                const double lo = std::min(a1, a2);
                const double hi = std::max(a1, a2);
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
                // Hyperbola: the transverse axis has -con / lambda > 0.
                const bool firstTransverse =
                    std::fabs(l1) > 1e-14 && (-con / l1) > 0.0;
                const double lt = firstTransverse ? l1 : l2;
                const double lc = firstTransverse ? l2 : l1;
                const double mx = firstTransverse ? u1x : u2x;
                const double my = firstTransverse ? u1y : u2y;
                const double wx = -my;
                const double wy = mx;
                const double a2 =
                    std::fabs(lt) > 1e-14 ? -con / lt : -1.0;
                const double b2 =
                    std::fabs(lc) > 1e-14 ? con / lc : -1.0;
                if (a2 > 0.0 && b2 > 0.0) {
                    const double a = std::sqrt(a2);
                    const double b = std::sqrt(b2);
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
                    const double n1x = b * mx + a * wx;
                    const double n1y = b * my + a * wy;
                    const double n2x = b * mx - a * wx;
                    const double n2y = b * my - a * wy;
                    const double k1 = -(n1x * cxN + n1y * cyN);
                    const double k2 = -(n2x * cxN + n2y * cyN);
                    r.functions.push_back(
                        "asymptote_1 ~ " + lineText(n1x, n1y, k1));
                    r.functions.push_back(
                        "asymptote_2 ~ " + lineText(n2x, n2y, k2));
                    const double q1 =
                        A * n1y * n1y - B * n1x * n1y + C * n1x * n1x;
                    const double q2 =
                        A * n2y * n2y - B * n2x * n2y + C * n2x * n2x;
                    const double scale =
                        std::max({std::fabs(A), std::fabs(B), std::fabs(C),
                                  1.0}) *
                        std::max(1.0, a2 + b2);
                    addCheck(r, "check.geom_conic_asymptote",
                             std::fabs(q1) <= 1e-6 * scale &&
                                 std::fabs(q2) <= 1e-6 * scale,
                             "", "", "A dx^2 + B dx dy + C dy^2 ~ 0");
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

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
