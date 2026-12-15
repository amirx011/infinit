// Infinit Lab — function graph and trajectory workbenches: scenes implementation.
// SPDX-License-Identifier: Apache-2.0

#include "visualization/plotting/internal.hpp"

namespace ode {

using namespace graph_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace graph_detail {

// Reads one exact coordinate from the topic text and evaluates it.  The scene
// is a drawing, so an unevaluable coordinate is a refusal, never a guess.
double sceneValue(const std::map<std::string, std::string>& values,
                  const std::string& key, double fallback, bool* ok) {
    const auto it = values.find(key);
    if (it == values.end() || it->second.empty()) return fallback;
    try {
        const Ex e = parseExpr(it->second);
        bool good = false;
        const double v = evalReal(e, {}, &good);
        if (!good || !std::isfinite(v)) {
            *ok = false;
            return fallback;
        }
        return v;
    } catch (...) {
        *ok = false;
        return fallback;
    }
}

} // namespace graph_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

GeomScene2DOutput buildGeomScene2D(const std::map<std::string, std::string>& values) {
    GeomScene2DOutput out;
    bool ok = true;

    double minX = 0.0;
    double maxX = 0.0;
    double minY = 0.0;
    double maxY = 0.0;
    bool haveBounds = false;
    const auto include = [&](double x, double y) {
        if (!std::isfinite(x) || !std::isfinite(y)) return;
        if (!haveBounds) {
            minX = maxX = x;
            minY = maxY = y;
            haveBounds = true;
            return;
        }
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
    };

    const auto addLine = [&](double a, double b, double c, const char* role) {
        GeomPrim2D p;
        p.kind = GeomPrim2D::Kind::Line;
        p.a = a;
        p.b = b;
        p.c = c;
        p.role = role;
        out.prims.push_back(p);
    };
    const auto addPoint = [&](double x, double y, const char* role) {
        GeomPrim2D p;
        p.kind = GeomPrim2D::Kind::Point;
        p.x = x;
        p.y = y;
        p.role = role;
        out.prims.push_back(p);
        include(x, y);
    };
    const auto addSegment = [&](double xa, double ya, double xb, double yb,
                                const char* role, bool dashed) {
        GeomPrim2D p;
        p.kind = GeomPrim2D::Kind::Segment;
        p.x = xa;
        p.y = ya;
        p.x2 = xb;
        p.y2 = yb;
        p.role = role;
        p.dashed = dashed;
        out.prims.push_back(p);
        include(xa, ya);
        include(xb, yb);
    };
    const auto addCircle = [&](double cx, double cy, double radius,
                               const char* role) {
        if (!std::isfinite(radius) || radius <= 0.0) return;
        GeomPrim2D p;
        p.kind = GeomPrim2D::Kind::Circle;
        p.x = cx;
        p.y = cy;
        p.r = radius;
        p.role = role;
        out.prims.push_back(p);
        include(cx - radius, cy - radius);
        include(cx + radius, cy + radius);
    };
    const auto finishBounds = [&](double cap) {
        if (!haveBounds) {
            out.xmin = -10;
            out.xmax = 10;
            out.ymin = -10;
            out.ymax = 10;
            return;
        }
        const double cx = (minX + maxX) / 2.0;
        const double cy = (minY + maxY) / 2.0;
        double half = std::max({3.0, 0.65 * (maxX - minX),
                                0.65 * (maxY - minY)});
        half = std::min(half, cap);
        out.xmin = cx - half;
        out.xmax = cx + half;
        out.ymin = cy - half;
        out.ymax = cy + half;
    };

    // ------------------------------------------------------- curve scenes
    const auto sceneIt = values.find("scene");
    std::string scene = sceneIt == values.end() ? "" : sceneIt->second;
    if (scene.empty()) {
        if (values.count("form")) {
            scene = "curve";
        } else if (values.count("field_f") || values.count("field_p") ||
                   values.count("f")) {
            scene = "isoclines";
        }
    }

    if (scene == "curve" || scene == "evolute") {
        const std::string form =
            values.count("form") ? values.at("form") : "parametric";
        const std::string var =
            values.count("var") ? values.at("var") : "t";
        Ex ex;
        Ex ey;
        try {
            if (form == "explicit") {
                ex = Sym(var);
                ey = simplify(parseExpr(values.count("y")
                                            ? values.at("y")
                                            : "(" + var + ")^2"));
            } else if (form == "polar") {
                const Ex radius = simplify(parseExpr(
                    values.count("r") ? values.at("r") : "1"));
                ex = Mul(radius, Fn("cos", {Sym(var)}));
                ey = Mul(radius, Fn("sin", {Sym(var)}));
            } else if (form == "parametric") {
                ex = simplify(parseExpr(values.count("x")
                                            ? values.at("x")
                                            : "cos(" + var + ")"));
                ey = simplify(parseExpr(values.count("y")
                                            ? values.at("y")
                                            : "sin(" + var + ")"));
            } else {
                out.error = "unknown curve form";
                return out;
            }
        } catch (...) {
            out.error = "invalid curve expression";
            return out;
        }
        if (!ex || !ey) {
            out.error = "invalid curve expression";
            return out;
        }

        const Ex dx = simplifyStrong(diff(ex, var));
        const Ex dy = simplifyStrong(diff(ey, var));
        const Ex ddx = simplifyStrong(diff(dx, var));
        const Ex ddy = simplifyStrong(diff(dy, var));
        const Ex speedSq = simplifyStrong(Add(Mul(dx, dx), Mul(dy, dy)));
        const Ex speed = simplifyStrong(Sqrt(speedSq));
        const Ex curvature = simplifyStrong(
            Mul(Add(Mul(dx, ddy), Mul(Num(-1), Mul(dy, ddx))),
                Pow(speed, Num(-3))));

        double lo = form == "explicit" ? -3.0 : -6.283185307179586;
        double hi = form == "explicit" ? 3.0 : 6.283185307179586;
        lo = sceneValue(values, "t0", lo, &ok);
        hi = sceneValue(values, "t1", hi, &ok);
        if (!ok || !(lo < hi)) {
            out.error = "invalid parameter range";
            return out;
        }
        const double at = sceneValue(values, "at",
                                     form == "explicit" ? 1.0 : 0.0, &ok);
        if (!ok) {
            out.error = "invalid parameter";
            return out;
        }

        const int samples = std::max(
            24, std::min(800, static_cast<int>(std::lround(
                                  sceneValue(values, "samples", 240, &ok)))));
        std::vector<std::pair<double, double>> points;
        points.reserve(static_cast<size_t>(samples) + 1);
        for (int i = 0; i <= samples; ++i) {
            const double t = lo + (hi - lo) * static_cast<double>(i) / samples;
            bool gx = false;
            bool gy = false;
            const double x = evalReal(ex, {{var, t}}, &gx);
            const double y = evalReal(ey, {{var, t}}, &gy);
            if (!gx || !gy || !std::isfinite(x) || !std::isfinite(y)) {
                points.emplace_back(std::nan(""), std::nan(""));
            } else {
                points.emplace_back(x, y);
                include(x, y);
            }
        }
        for (size_t i = 1; i < points.size(); ++i) {
            const auto& p = points[i - 1];
            const auto& q = points[i];
            if (std::isfinite(p.first) && std::isfinite(q.first)) {
                addSegment(p.first, p.second, q.first, q.second, "curve", false);
            }
        }

        double span = 4.0;
        if (haveBounds) span = std::max(maxX - minX, maxY - minY);
        const double arrow = std::max(0.2, 0.14 * span);

        bool pxOk = false;
        bool pyOk = false;
        const double px = evalReal(ex, {{var, at}}, &pxOk);
        const double py = evalReal(ey, {{var, at}}, &pyOk);
        if (pxOk && pyOk && std::isfinite(px) && std::isfinite(py)) {
            addPoint(px, py, "p");
            bool sOk = false;
            const double sp = evalReal(speed, {{var, at}}, &sOk);
            if (sOk && std::isfinite(sp) && sp > 1e-12) {
                bool txOk = false;
                bool tyOk = false;
                const double tx = evalReal(dx, {{var, at}}, &txOk) / sp;
                const double ty = evalReal(dy, {{var, at}}, &tyOk) / sp;
                if (txOk && tyOk) {
                    addSegment(px, py, px + arrow * tx, py + arrow * ty,
                               "tangent", false);
                    addSegment(px, py, px - arrow * ty, py + arrow * tx,
                               "normal", true);
                }
            }
        }

        if (scene == "evolute") {
            bool kOk = false;
            const double kappa = evalReal(curvature, {{var, at}}, &kOk);
            if (kOk && std::isfinite(kappa) && std::fabs(kappa) > 1e-12) {
                bool nxOk = false;
                bool nyOk = false;
                const double nx = -evalReal(dy, {{var, at}}, &nxOk) /
                                  evalReal(speed, {{var, at}}, &nxOk);
                const double ny = evalReal(dx, {{var, at}}, &nyOk) /
                                  evalReal(speed, {{var, at}}, &nyOk);
                if (nxOk && nyOk && std::isfinite(nx) && std::isfinite(ny)) {
                    const double cx = px + nx / kappa;
                    const double cy = py + ny / kappa;
                    addCircle(cx, cy, std::fabs(1.0 / kappa), "osculating");
                    addPoint(cx, cy, "center");
                }
            }
            // The evolute is the locus of the centres of curvature.
            std::vector<std::pair<double, double>> evolute;
            evolute.reserve(static_cast<size_t>(samples) + 1);
            for (int i = 0; i <= samples; ++i) {
                const double t =
                    lo + (hi - lo) * static_cast<double>(i) / samples;
                bool sOk = false;
                bool kOk2 = false;
                const double sp = evalReal(speed, {{var, t}}, &sOk);
                const double k = evalReal(curvature, {{var, t}}, &kOk2);
                bool xOk = false;
                bool yOk = false;
                const double x = evalReal(ex, {{var, t}}, &xOk);
                const double y = evalReal(ey, {{var, t}}, &yOk);
                bool dxOk = false;
                bool dyOk = false;
                const double vx = evalReal(dx, {{var, t}}, &dxOk);
                const double vy = evalReal(dy, {{var, t}}, &dyOk);
                if (!sOk || !kOk2 || !xOk || !yOk || !dxOk || !dyOk ||
                    !std::isfinite(sp) || !std::isfinite(k) ||
                    std::fabs(sp) < 1e-12 || std::fabs(k) < 1e-12) {
                    evolute.emplace_back(std::nan(""), std::nan(""));
                    continue;
                }
                const double exv = x - vy / (sp * k);
                const double eyv = y + vx / (sp * k);
                evolute.emplace_back(exv, eyv);
                include(exv, eyv);
            }
            for (size_t i = 1; i < evolute.size(); ++i) {
                const auto& p = evolute[i - 1];
                const auto& q = evolute[i];
                if (std::isfinite(p.first) && std::isfinite(q.first)) {
                    addSegment(p.first, p.second, q.first, q.second, "evolute",
                               true);
                }
            }
        }

        finishBounds(40.0);
        out.ok = true;
        return out;
    }

    // --------------------------------------------------- isocline scenes
    if (scene == "isoclines") {
        const std::string xv = values.count("x") ? values.at("x") : "x";
        const std::string yv = values.count("y") ? values.at("y") : "y";
        const std::string rawF =
            values.count("field_f") ? values.at("field_f")
            : values.count("f")     ? values.at("f")
                                    : "";
        Ex slope;
        Ex p;
        Ex q;
        std::vector<double> ms;
        try {
            if (values.count("m")) {
                const std::string raw = values.at("m");
                std::string piece;
                for (size_t i = 0; i <= raw.size(); ++i) {
                    if (i == raw.size() || raw[i] == ',') {
                        if (!piece.empty()) {
                            bool mok = true;
                            const double m =
                                sceneValue({{"m", piece}}, "m", 0.0, &mok);
                            if (!mok) {
                                out.error = "invalid isocline slope";
                                return out;
                            }
                            ms.push_back(m);
                        }
                        piece.clear();
                    } else if (!std::isspace(static_cast<unsigned char>(raw[i]))) {
                        piece.push_back(raw[i]);
                    }
                }
            }
            if (ms.empty()) ms.push_back(0.0);
            if (!rawF.empty()) {
                slope = simplify(parseExpr(rawF));
            } else {
                p = simplify(parseExpr(
                    values.count("field_p") ? values.at("field_p")
                    : values.count("p")     ? values.at("p")
                                            : "1"));
                q = simplify(parseExpr(
                    values.count("field_q") ? values.at("field_q")
                    : values.count("q")     ? values.at("q")
                                            : "y - x"));
                slope = simplifyStrong(Mul(q, Pow(p, Num(-1))));
            }
        } catch (...) {
            out.error = "invalid isocline field";
            return out;
        }
        if (!slope) {
            out.error = "invalid isocline field";
            return out;
        }

        const double xmin = sceneValue(values, "xmin", -5.0, &ok);
        const double xmax = sceneValue(values, "xmax", 5.0, &ok);
        const double ymin = sceneValue(values, "ymin", -5.0, &ok);
        const double ymax = sceneValue(values, "ymax", 5.0, &ok);
        if (!ok || !(xmin < xmax) || !(ymin < ymax)) {
            out.error = "invalid window";
            return out;
        }
        const int grid = std::max(
            5, std::min(41, static_cast<int>(std::lround(
                                  sceneValue(values, "grid", 19, &ok)))));
        const double cell = std::min((xmax - xmin) / grid, (ymax - ymin) / grid);
        for (int i = 0; i <= grid; ++i) {
            const double x = xmin + (xmax - xmin) * i / grid;
            for (int j = 0; j <= grid; ++j) {
                const double y = ymin + (ymax - ymin) * j / grid;
                bool sok = false;
                const double s = evalReal(slope, {{xv, x}, {yv, y}}, &sok);
                if (!sok || !std::isfinite(s)) continue;
                include(x, y);
                const double norm = std::sqrt(1.0 + s * s);
                const double ux = 1.0 / norm;
                const double uy = s / norm;
                const double half = 0.35 * cell;
                addSegment(x - half * ux, y - half * uy, x + half * ux,
                           y + half * uy, "field", false);
            }
        }

        // Marching squares on each level set g(x, y) = 0.
        const int ng = 70;
        for (const double m : ms) {
            const Ex level =
                rawF.empty()
                    ? simplifyStrong(Add(
                          q, Mul(Num(-1),
                                 Mul(Num(Rational::fromDouble(m)), p))))
                    : simplifyStrong(Add(
                          slope,
                          Mul(Num(-1), Num(Rational::fromDouble(m)))));
            bool drew = false;
            auto sampleLevel = [&](double x, double y, bool* good) {
                return evalReal(level, {{xv, x}, {yv, y}}, good);
            };
            for (int i = 0; i < ng; ++i) {
                const double xa = xmin + (xmax - xmin) * i / ng;
                const double xb = xmin + (xmax - xmin) * (i + 1) / ng;
                for (int j = 0; j < ng; ++j) {
                    const double ya = ymin + (ymax - ymin) * j / ng;
                    const double yb = ymin + (ymax - ymin) * (j + 1) / ng;
                    bool o00 = false, o10 = false, o11 = false, o01 = false;
                    const double v00 = sampleLevel(xa, ya, &o00);
                    const double v10 = sampleLevel(xb, ya, &o10);
                    const double v11 = sampleLevel(xb, yb, &o11);
                    const double v01 = sampleLevel(xa, yb, &o01);
                    if (!o00 || !o10 || !o11 || !o01) continue;
                    std::vector<std::pair<double, double>> hits;
                    auto edge = [&](double x1, double y1, double v1, double x2,
                                    double y2, double v2) {
                        if ((v1 < 0.0) == (v2 < 0.0)) return;
                        const double d = v1 - v2;
                        if (std::fabs(d) < 1e-18) return;
                        const double t = v1 / d;
                        hits.emplace_back(x1 + t * (x2 - x1),
                                          y1 + t * (y2 - y1));
                    };
                    edge(xa, ya, v00, xb, ya, v10);
                    edge(xb, ya, v10, xb, yb, v11);
                    edge(xb, yb, v11, xa, yb, v01);
                    edge(xa, yb, v01, xa, ya, v00);
                    if (hits.size() >= 2) {
                        addSegment(hits[0].first, hits[0].second,
                                   hits[1].first, hits[1].second, "isocline",
                                   false);
                        drew = true;
                    }
                }
            }
            // A level set that touches zero without crossing it, such as
            // x^2 + y^2 = 0, has no sign change for marching squares; keep the
            // single point so the picture still shows the isocline.
            if (!drew) {
                double best = std::numeric_limits<double>::infinity();
                double bx = 0.0;
                double by = 0.0;
                for (int i = 0; i <= ng; ++i) {
                    const double x = xmin + (xmax - xmin) * i / ng;
                    for (int j = 0; j <= ng; ++j) {
                        const double y = ymin + (ymax - ymin) * j / ng;
                        bool vok = false;
                        const double v = sampleLevel(x, y, &vok);
                        if (vok && std::isfinite(v) && std::fabs(v) < best) {
                            best = std::fabs(v);
                            bx = x;
                            by = y;
                        }
                    }
                }
                if (std::isfinite(best) && best < 1e-9 * (1.0 + std::fabs(m))) {
                    addPoint(bx, by, "isocline");
                }
            }
        }
        finishBounds(30.0);
        out.ok = true;
        return out;
    }

    // ------------------------------------------------------ phase scenes
    if (scene == "phase") {
        const std::string rawF = values.count("f") ? values.at("f") : "";
        const std::string rawG = values.count("g") ? values.at("g") : "";
        const bool nonlinear = !rawF.empty() || !rawG.empty();

        const double xmin = sceneValue(values, "xmin", -5.0, &ok);
        const double xmax = sceneValue(values, "xmax", 5.0, &ok);
        const double ymin = sceneValue(values, "ymin", -5.0, &ok);
        const double ymax = sceneValue(values, "ymax", 5.0, &ok);
        if (!ok || !(xmin < xmax) || !(ymin < ymax)) {
            out.error = "invalid window";
            return out;
        }
        const int grid = std::max(
            5, std::min(41, static_cast<int>(std::lround(
                                  sceneValue(values, "grid", 19, &ok)))));
        const double cell = std::min((xmax - xmin) / grid, (ymax - ymin) / grid);

        double a = 0.0;
        double b = 1.0;
        double c = -1.0;
        double d = 0.0;
        double eqX = 0.0;
        double eqY = 0.0;
        Ex fieldX;
        Ex fieldY;
        if (nonlinear) {
            try {
                fieldX = simplify(parseExpr(rawF.empty() ? "0" : rawF));
                fieldY = simplify(parseExpr(rawG.empty() ? "0" : rawG));
            } catch (...) {
                out.error = "invalid phase field";
                return out;
            }
            if (!fieldX || !fieldY) {
                out.error = "invalid phase field";
                return out;
            }
            eqX = sceneValue(values, "x0", 0.0, &ok);
            eqY = sceneValue(values, "y0", 0.0, &ok);
            if (!ok || !std::isfinite(eqX) || !std::isfinite(eqY)) {
                out.error = "invalid equilibrium";
                return out;
            }
            const Ex fx = simplifyStrong(diff(fieldX, "x"));
            const Ex fy = simplifyStrong(diff(fieldX, "y"));
            const Ex gx = simplifyStrong(diff(fieldY, "x"));
            const Ex gy = simplifyStrong(diff(fieldY, "y"));
            bool aok = false;
            bool bok = false;
            bool cok = false;
            bool dok = false;
            a = evalReal(fx, {{"x", eqX}, {"y", eqY}}, &aok);
            b = evalReal(fy, {{"x", eqX}, {"y", eqY}}, &bok);
            c = evalReal(gx, {{"x", eqX}, {"y", eqY}}, &cok);
            d = evalReal(gy, {{"x", eqX}, {"y", eqY}}, &dok);
            if (!aok || !bok || !cok || !dok || !std::isfinite(a) ||
                !std::isfinite(b) || !std::isfinite(c) || !std::isfinite(d)) {
                out.error = "invalid phase field";
                return out;
            }
        } else {
            a = sceneValue(values, "a", 0.0, &ok);
            b = sceneValue(values, "b", 1.0, &ok);
            c = sceneValue(values, "c", -1.0, &ok);
            d = sceneValue(values, "d", 0.0, &ok);
            if (!ok) {
                out.error = "invalid phase coefficients";
                return out;
            }
        }

        auto fieldAt = [&](double x, double y, double* vx, double* vy) {
            if (!nonlinear) {
                *vx = a * x + b * y;
                *vy = c * x + d * y;
                return true;
            }
            bool xok = false;
            bool yok = false;
            *vx = evalReal(fieldX, {{"x", x}, {"y", y}}, &xok);
            *vy = evalReal(fieldY, {{"x", x}, {"y", y}}, &yok);
            return xok && yok;
        };

        for (int i = 0; i <= grid; ++i) {
            const double x = xmin + (xmax - xmin) * i / grid;
            for (int j = 0; j <= grid; ++j) {
                const double y = ymin + (ymax - ymin) * j / grid;
                double vx = 0.0;
                double vy = 0.0;
                if (!fieldAt(x, y, &vx, &vy)) continue;
                const double norm = std::hypot(vx, vy);
                if (!std::isfinite(norm) || norm < 1e-12) continue;
                include(x, y);
                const double half = 0.35 * cell;
                addSegment(x - half * vx / norm, y - half * vy / norm,
                           x + half * vx / norm, y + half * vy / norm, "field",
                           false);
            }
        }

        if (nonlinear) {
            auto drawLevel = [&](const Ex& level, const char* role) {
                const int ng = 70;
                for (int i = 0; i < ng; ++i) {
                    const double xa = xmin + (xmax - xmin) * i / ng;
                    const double xb = xmin + (xmax - xmin) * (i + 1) / ng;
                    for (int j = 0; j < ng; ++j) {
                        const double ya = ymin + (ymax - ymin) * j / ng;
                        const double yb = ymin + (ymax - ymin) * (j + 1) / ng;
                        bool o00 = false, o10 = false, o11 = false, o01 = false;
                        const double v00 =
                            evalReal(level, {{"x", xa}, {"y", ya}}, &o00);
                        const double v10 =
                            evalReal(level, {{"x", xb}, {"y", ya}}, &o10);
                        const double v11 =
                            evalReal(level, {{"x", xb}, {"y", yb}}, &o11);
                        const double v01 =
                            evalReal(level, {{"x", xa}, {"y", yb}}, &o01);
                        if (!o00 || !o10 || !o11 || !o01) continue;
                        std::vector<std::pair<double, double>> hits;
                        auto edge = [&](double x1, double y1, double v1,
                                        double x2, double y2, double v2) {
                            if ((v1 < 0.0) == (v2 < 0.0)) return;
                            const double den = v1 - v2;
                            if (std::fabs(den) < 1e-18) return;
                            const double t = v1 / den;
                            hits.emplace_back(x1 + t * (x2 - x1),
                                              y1 + t * (y2 - y1));
                        };
                        edge(xa, ya, v00, xb, ya, v10);
                        edge(xb, ya, v10, xb, yb, v11);
                        edge(xb, yb, v11, xa, yb, v01);
                        edge(xa, yb, v01, xa, ya, v00);
                        if (hits.size() >= 2) {
                            addSegment(hits[0].first, hits[0].second,
                                       hits[1].first, hits[1].second, role,
                                       false);
                        }
                    }
                }
            };
            drawLevel(fieldX, "nullcline_x");
            drawLevel(fieldY, "nullcline_y");
            addPoint(eqX, eqY, "center");
        } else {
            addLine(a, b, 0.0, "nullcline_x");
            addLine(c, d, 0.0, "nullcline_y");
        }

        const double tr = a + d;
        const double det = a * d - b * c;
        const double disc = tr * tr - 4.0 * det;
        if (disc >= 0.0) {
            const double root = std::sqrt(std::max(0.0, disc));
            const double l1 = 0.5 * (tr + root);
            const double l2 = 0.5 * (tr - root);
            const double px = nonlinear ? eqX : 0.0;
            const double py = nonlinear ? eqY : 0.0;
            auto eigenline = [&](double lam, const char* role) {
                double vx = b;
                double vy = lam - a;
                if (std::fabs(vx) < 1e-12 && std::fabs(vy) < 1e-12) {
                    vx = lam - d;
                    vy = c;
                }
                if (std::fabs(vx) < 1e-12 && std::fabs(vy) < 1e-12) {
                    vx = 1.0;
                    vy = 0.0;
                }
                const double la = vy;
                const double lb = -vx;
                addLine(la, lb, -(la * px + lb * py), role);
            };
            eigenline(l1, l1 < 0.0 ? "stable" : "unstable");
            if (std::fabs(l1 - l2) > 1e-12) {
                eigenline(l2, l2 < 0.0 ? "stable" : "unstable");
            }
        }
        finishBounds(30.0);
        out.ok = true;
        return out;
    }

    // ------------------------------------------------------------ two lines
    const bool hasLine = values.count("a1") || values.count("b1") ||
                         values.count("c1") || values.count("a2") ||
                         values.count("b2") || values.count("c2");
    if (hasLine || values.empty()) {
        const double a1 = sceneValue(values, "a1", 1.0, &ok);
        const double b1 = sceneValue(values, "b1", -1.0, &ok);
        const double c1 = sceneValue(values, "c1", 0.0, &ok);
        const double a2 = sceneValue(values, "a2", 1.0, &ok);
        const double b2 = sceneValue(values, "b2", 1.0, &ok);
        const double c2 = sceneValue(values, "c2", -2.0, &ok);
        const double x0 = sceneValue(values, "x0", 3.0, &ok);
        const double y0 = sceneValue(values, "y0", 0.0, &ok);
        if (!ok) {
            out.error = "invalid coordinate";
            return out;
        }

        const double n1sq = a1 * a1 + b1 * b1;
        const double n2sq = a2 * a2 + b2 * b2;
        if (n1sq < 1e-24 || n2sq < 1e-24) {
            out.error = "degenerate line";
            return out;
        }

        const double det = a1 * b2 - a2 * b1;
        const bool unique = std::fabs(det) > 1e-12;
        double px = 0.0;
        double py = 0.0;
        if (unique) {
            px = (-c1 * b2 + b1 * c2) / det;
            py = (-a1 * c2 + c1 * a2) / det;
        }

        // The query point, its foot on the first line, and the reflection.
        const double signedDist = a1 * x0 + b1 * y0 + c1;
        const double fx = x0 - signedDist * a1 / n1sq;
        const double fy = y0 - signedDist * b1 / n1sq;
        const double rx = 2.0 * fx - x0;
        const double ry = 2.0 * fy - y0;

        include(x0, y0);
        include(fx, fy);
        include(rx, ry);
        // A near-parallel pair can put the intersection far outside the useful
        // picture; draw it, but do not let it shrink everything else to a dot.
        const bool nearIntersection =
            unique && std::hypot(px - x0, py - y0) < 40.0;
        if (nearIntersection) include(px, py);
        finishBounds(20.0);

        addLine(a1, b1, c1, "l1");
        addLine(a2, b2, c2, "l2");
        addSegment(x0, y0, fx, fy, "qf", true);
        addSegment(x0, y0, rx, ry, "qr", true);
        if (unique) addPoint(px, py, "p");
        addPoint(x0, y0, "q");
        addPoint(fx, fy, "f");
        addPoint(rx, ry, "r");

        out.ok = true;
        return out;
    }

    // ------------------------------------------------------------ circles
    const bool hasCircle = values.count("h1") || values.count("k1") ||
                           values.count("r1") || values.count("h2") ||
                           values.count("k2") || values.count("r2") ||
                           values.count("h3") || values.count("k3") ||
                           values.count("r3");
    if (hasCircle) {
        const double h1 = sceneValue(values, "h1", 0.0, &ok);
        const double k1 = sceneValue(values, "k1", 0.0, &ok);
        const double r1 = sceneValue(values, "r1", 5.0, &ok);
        const double h2 = sceneValue(values, "h2", 4.0, &ok);
        const double k2 = sceneValue(values, "k2", 0.0, &ok);
        const double r2 = sceneValue(values, "r2", 3.0, &ok);
        const double h3 = sceneValue(values, "h3", 0.0, &ok);
        const double k3 = sceneValue(values, "k3", 4.0, &ok);
        const double r3 = sceneValue(values, "r3", 3.0, &ok);
        const double x0 = sceneValue(values, "x0", 6.0, &ok);
        const double y0 = sceneValue(values, "y0", 8.0, &ok);
        if (!ok) {
            out.error = "invalid coordinate";
            return out;
        }
        addCircle(h1, k1, r1, "c1");
        addCircle(h2, k2, r2, "c2");
        addCircle(h3, k3, r3, "c3");
        addPoint(h1, k1, "o1");
        addPoint(h2, k2, "o2");
        addPoint(h3, k3, "o3");
        addPoint(x0, y0, "q");

        // Radical centre of the three circles, by a 2x2 numeric solve.
        const double a1 = 2.0 * (h2 - h1);
        const double b1 = 2.0 * (k2 - k1);
        const double c1 = h1 * h1 + k1 * k1 - r1 * r1 -
                          (h2 * h2 + k2 * k2 - r2 * r2);
        const double a2 = 2.0 * (h3 - h1);
        const double b2 = 2.0 * (k3 - k1);
        const double c2 = h1 * h1 + k1 * k1 - r1 * r1 -
                          (h3 * h3 + k3 * k3 - r3 * r3);
        const double det = a1 * b2 - a2 * b1;
        if (std::fabs(det) > 1e-12) {
            addPoint((c1 * b2 - c2 * b1) / det,
                     (a1 * c2 - a2 * c1) / det, "radical");
        }

        // Intersection of the first two circles.
        const double dx = h2 - h1;
        const double dy = k2 - k1;
        const double d = std::hypot(dx, dy);
        if (d > 1e-12) {
            const double a = (r1 * r1 - r2 * r2 + d * d) / (2.0 * d);
            const double hSq = r1 * r1 - a * a;
            if (hSq >= -1e-12) {
                const double hh = std::sqrt(std::max(0.0, hSq));
                const double mx = h1 + a * dx / d;
                const double my = k1 + a * dy / d;
                const double ox = -dy / d;
                const double oy = dx / d;
                addPoint(mx + hh * ox, my + hh * oy, "i1");
                if (hh > 1e-9) addPoint(mx - hh * ox, my - hh * oy, "i2");
            }
        }

        finishBounds(60.0);
        out.ok = true;
        return out;
    }

    // ------------------------------------------------------------ similarity
    const bool hasSimilarity = values.count("m");
    if (hasSimilarity) {
        const double ax = sceneValue(values, "x1", 0.0, &ok);
        const double ay = sceneValue(values, "y1", 0.0, &ok);
        const double bx = sceneValue(values, "x2", 6.0, &ok);
        const double by = sceneValue(values, "y2", 0.0, &ok);
        const double cx = sceneValue(values, "x3", 0.0, &ok);
        const double cy = sceneValue(values, "y3", 8.0, &ok);
        const double m = sceneValue(values, "m", 2.0, &ok);
        const double n = sceneValue(values, "n", 1.0, &ok);
        if (!ok) {
            out.error = "invalid coordinate";
            return out;
        }
        if (m <= 0.0 || n <= 0.0) {
            out.error = "nonpositive ratio";
            return out;
        }
        addSegment(ax, ay, bx, by, "tri", false);
        addSegment(bx, by, cx, cy, "tri", false);
        addSegment(cx, cy, ax, ay, "tri", false);

        const double px = (n * ax + m * bx) / (m + n);
        const double py = (n * ay + m * by) / (m + n);
        addPoint(px, py, "p");
        if (std::fabs(m - n) > 1e-12) {
            addPoint((m * bx - n * ax) / (m - n),
                     (m * by - n * ay) / (m - n), "external");
        }
        addPoint((ax + bx) / 2.0, (ay + by) / 2.0, "mid");

        const double ab = std::hypot(bx - ax, by - ay);
        const double ac = std::hypot(cx - ax, cy - ay);
        if (ab + ac > 1e-12) {
            const double dx = (ac * bx + ab * cx) / (ab + ac);
            const double dy = (ac * by + ab * cy) / (ab + ac);
            addSegment(ax, ay, dx, dy, "bisector", false);
            addPoint(dx, dy, "angle_bisector");
        }
        addPoint((ax + bx + cx) / 3.0, (ay + by + cy) / 3.0, "g");
        addSegment((bx + cx) / 2.0, (by + cy) / 2.0,
                   (cx + ax) / 2.0, (cy + ay) / 2.0, "medial", true);
        addSegment((cx + ax) / 2.0, (cy + ay) / 2.0,
                   (ax + bx) / 2.0, (ay + by) / 2.0, "medial", true);
        addSegment((ax + bx) / 2.0, (ay + by) / 2.0,
                   (bx + cx) / 2.0, (by + cy) / 2.0, "medial", true);

        addPoint(ax, ay, "v1");
        addPoint(bx, by, "v2");
        addPoint(cx, cy, "v3");
        finishBounds(40.0);
        out.ok = true;
        return out;
    }

    // ------------------------------------------------------------ polygon
    const bool hasPolygon = values.count("n") || values.count("px") ||
                            values.count("py") || values.count("x4") ||
                            values.count("x5") || values.count("x12");
    if (hasPolygon) {
        int count = static_cast<int>(
            std::llround(sceneValue(values, "n", 5.0, &ok)));
        if (!ok || count < 3 || count > 12) {
            out.error = "invalid polygon size";
            return out;
        }
        static const double kDefaultX[] = {0, 4, 4, 2, 0};
        static const double kDefaultY[] = {0, 0, 3, 1, 3};
        std::vector<std::pair<double, double>> points;
        points.reserve(static_cast<size_t>(count));
        for (int i = 1; i <= count; ++i) {
            const std::string xs = "x" + std::to_string(i);
            const std::string ys = "y" + std::to_string(i);
            const double fallbackX = i <= 5 ? kDefaultX[i - 1] : 0.0;
            const double fallbackY = i <= 5 ? kDefaultY[i - 1] : 0.0;
            points.emplace_back(sceneValue(values, xs, fallbackX, &ok),
                                sceneValue(values, ys, fallbackY, &ok));
        }
        if (!ok) {
            out.error = "invalid coordinate";
            return out;
        }
        for (int i = 0; i < count; ++i) {
            const auto& a = points[static_cast<size_t>(i)];
            const auto& b = points[static_cast<size_t>((i + 1) % count)];
            addSegment(a.first, a.second, b.first, b.second, "poly", false);
            addPoint(a.first, a.second,
                     ("v" + std::to_string(i + 1)).c_str());
        }
        const double px = sceneValue(values, "px", 1.0, &ok);
        const double py = sceneValue(values, "py", 1.5, &ok);
        if (!ok) {
            out.error = "invalid coordinate";
            return out;
        }
        addPoint(px, py, "q");

        // Andrew's monotone chain, numeric mirror of the topic's exact hull.
        std::vector<std::pair<double, double>> sorted = points;
        std::sort(sorted.begin(), sorted.end(),
                  [](const auto& a, const auto& b) {
                      if (std::fabs(a.first - b.first) > 1e-12)
                          return a.first < b.first;
                      return a.second < b.second;
                  });
        sorted.erase(std::unique(sorted.begin(), sorted.end(),
                                 [](const auto& a, const auto& b) {
                                     return std::fabs(a.first - b.first) <= 1e-12 &&
                                            std::fabs(a.second - b.second) <= 1e-12;
                                 }),
                     sorted.end());
        const auto cross = [](const auto& o, const auto& a, const auto& b) {
            return (a.first - o.first) * (b.second - o.second) -
                   (a.second - o.second) * (b.first - o.first);
        };
        std::vector<std::pair<double, double>> hull;
        for (const auto& p : sorted) {
            while (hull.size() >= 2 &&
                   cross(hull[hull.size() - 2], hull.back(), p) <= 1e-12) {
                hull.pop_back();
            }
            hull.push_back(p);
        }
        const size_t lowerSize = hull.size();
        for (size_t i = sorted.size(); i-- > 0;) {
            const auto& p = sorted[i];
            while (hull.size() > lowerSize &&
                   cross(hull[hull.size() - 2], hull.back(), p) <= 1e-12) {
                hull.pop_back();
            }
            hull.push_back(p);
        }
        if (hull.size() > 1) hull.pop_back();
        for (size_t i = 0; i < hull.size(); ++i) {
            const auto& a = hull[i];
            const auto& b = hull[(i + 1) % hull.size()];
            addSegment(a.first, a.second, b.first, b.second, "hull", false);
        }

        // Area-weighted centroid of the input polygon.
        double twice = 0.0;
        double cxNum = 0.0;
        double cyNum = 0.0;
        for (int i = 0; i < count; ++i) {
            const auto& a = points[static_cast<size_t>(i)];
            const auto& b = points[static_cast<size_t>((i + 1) % count)];
            const double c = a.first * b.second - b.first * a.second;
            twice += c;
            cxNum += (a.first + b.first) * c;
            cyNum += (a.second + b.second) * c;
        }
        if (std::fabs(twice) > 1e-12) {
            addPoint(cxNum / (3.0 * twice), cyNum / (3.0 * twice), "centroid");
        }

        finishBounds(60.0);
        out.ok = true;
        return out;
    }

    // ------------------------------------------------------------ triangle centres
    if (values.count("x1") || values.count("y1") || values.count("x2") ||
        values.count("y2") || values.count("x3") || values.count("y3")) {
        const double ax = sceneValue(values, "x1", 0.0, &ok);
        const double ay = sceneValue(values, "y1", 0.0, &ok);
        const double bx = sceneValue(values, "x2", 4.0, &ok);
        const double by = sceneValue(values, "y2", 0.0, &ok);
        const double cx = sceneValue(values, "x3", 0.0, &ok);
        const double cy = sceneValue(values, "y3", 3.0, &ok);
        if (!ok) {
            out.error = "invalid coordinate";
            return out;
        }
        const double twiceArea =
            (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        if (std::fabs(twiceArea) < 1e-12) {
            out.error = "collinear points";
            return out;
        }
        addSegment(ax, ay, bx, by, "tri", false);
        addSegment(bx, by, cx, cy, "tri", false);
        addSegment(cx, cy, ax, ay, "tri", false);

        const double gx = (ax + bx + cx) / 3.0;
        const double gy = (ay + by + cy) / 3.0;
        const double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) +
                                cx * (ay - by));
        const double ox = ((ax * ax + ay * ay) * (by - cy) +
                           (bx * bx + by * by) * (cy - ay) +
                           (cx * cx + cy * cy) * (ay - by)) / d;
        const double oy = ((ax * ax + ay * ay) * (cx - bx) +
                           (bx * bx + by * by) * (ax - cx) +
                           (cx * cx + cy * cy) * (bx - ax)) / d;
        const double sideA = std::hypot(cx - bx, cy - by);
        const double sideB = std::hypot(ax - cx, ay - cy);
        const double sideC = std::hypot(bx - ax, by - ay);
        const double perimeter = sideA + sideB + sideC;
        const double ix = (sideA * ax + sideB * bx + sideC * cx) / perimeter;
        const double iy = (sideA * ay + sideB * by + sideC * cy) / perimeter;
        const double hx = ax + bx + cx - 2.0 * ox;
        const double hy = ay + by + cy - 2.0 * oy;
        const double nx = (ox + hx) / 2.0;
        const double ny = (oy + hy) / 2.0;
        const double circumRadius = std::hypot(ox - ax, oy - ay);

        addCircle(ox, oy, circumRadius, "circum");
        addSegment(ox, oy, hx, hy, "euler", true);
        addPoint(ax, ay, "v1");
        addPoint(bx, by, "v2");
        addPoint(cx, cy, "v3");
        addPoint(gx, gy, "g");
        addPoint(ox, oy, "o");
        addPoint(ix, iy, "i");
        addPoint(hx, hy, "h");
        addPoint(nx, ny, "n");

        finishBounds(40.0);
        out.ok = true;
        return out;
    }

    out.error = "no scene";
    return out;
}

} // namespace ode
