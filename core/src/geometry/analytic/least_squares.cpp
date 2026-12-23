// infinit — linear-algebra, conic, quadric and least-squares geometry: least_squares implementation.
// SPDX-License-Identifier: Apache-2.0

#include "geometry/analytic/internal.hpp"

namespace ode {

using namespace geometry_lin_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace geometry_lin_detail {

// ------------------------------------------------------------- least squares
bool solveLinearExact(std::vector<std::vector<Ex>> A, std::vector<Ex> b,
                      std::vector<Ex>* x) {
    const int n = static_cast<int>(A.size());
    for (int col = 0; col < n; ++col) {
        int pivot = -1;
        double bestMagnitude = -1.0;
        for (int row = col; row < n; ++row) {
            if (geom::isZeroEx(A[row][col])) continue;
            bool ok = false;
            const double value = geom::realValue(A[row][col], &ok);
            const double magnitude =
                ok && std::isfinite(value) ? std::fabs(value) : 0.0;
            if (pivot < 0 || magnitude > bestMagnitude) {
                pivot = row;
                bestMagnitude = magnitude;
            }
        }
        if (pivot < 0) return false;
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
        if (geom::isZeroEx(sxx) && geom::isZeroEx(syy) &&
            geom::isZeroEx(sxy)) {
            geom::failCode(r, "geom_singular_normal_equations",
                           "the point cloud collapses to its centroid");
            return r;
        }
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
    if (kind == "line") {
        degree = 1;
        degOk = true;
    }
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

} // namespace geometry_lin_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
