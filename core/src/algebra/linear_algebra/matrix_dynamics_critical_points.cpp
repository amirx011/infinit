// infinit — calculus workbench topics: matrix dynamics critical points implementation.
// SPDX-License-Identifier: Apache-2.0

#include "workbenches/internal.hpp"
#include "algebra/linear_algebra/advanced_linear.hpp"
#include "algebra/linear_algebra/advanced_linear_detail.hpp"
#include "foundation/numeric/numeric.hpp"

#include <complex>

namespace ode {

using namespace topics_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace topics_detail {

bool evalBivariate(const Ex& f, double x, double y, double& out) {
    bool ok = false;
    out = evalReal(f, {{"x", x}, {"y", y}}, &ok);
    return ok && std::isfinite(out);
}

bool newtonCritical(const Ex& f, const Ex& g, const Ex& fx, const Ex& fy,
                    const Ex& gx, const Ex& gy, double startX, double startY,
                    double xmin, double xmax, double ymin, double ymax,
                    PlanarPoint& found) {
    const double span = std::max(std::max(xmax - xmin, ymax - ymin), 1.0);
    const double margin = 0.35 * span;
    double x = startX;
    double y = startY;
    for (int iter = 0; iter < 60; ++iter) {
        double fv = 0.0, gv = 0.0;
        if (!evalBivariate(f, x, y, fv) || !evalBivariate(g, x, y, gv)) return false;
        const double norm = std::fabs(fv) + std::fabs(gv);
        if (norm <= 1e-11 * (1.0 + std::fabs(x) + std::fabs(y))) {
            found.x = x;
            found.y = y;
            return true;
        }
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        if (!evalBivariate(fx, x, y, j11) || !evalBivariate(fy, x, y, j12) ||
            !evalBivariate(gx, x, y, j21) || !evalBivariate(gy, x, y, j22))
            return false;
        const double det = j11 * j22 - j12 * j21;
        const double jScale = std::fabs(j11) + std::fabs(j12) + std::fabs(j21) +
                              std::fabs(j22);
        if (std::fabs(det) <= 1e-12 * (1.0 + jScale)) return false;
        double dx = (-fv * j22 + gv * j12) / det;
        double dy = (-j11 * gv + j21 * fv) / det;
        if (!std::isfinite(dx) || !std::isfinite(dy)) return false;
        const double maxStep = 0.5 * span;
        const double stepLength = std::hypot(dx, dy);
        if (stepLength > maxStep) {
            dx *= maxStep / stepLength;
            dy *= maxStep / stepLength;
        }
        bool accepted = false;
        double damping = 1.0;
        for (int line = 0; line < 12; ++line) {
            const double nx = x + damping * dx;
            const double ny = y + damping * dy;
            if (nx < xmin - margin || nx > xmax + margin || ny < ymin - margin ||
                ny > ymax + margin) {
                damping *= 0.5;
                continue;
            }
            double nf = 0.0, ng = 0.0;
            if (!evalBivariate(f, nx, ny, nf) || !evalBivariate(g, nx, ny, ng)) {
                damping *= 0.5;
                continue;
            }
            if (std::fabs(nf) + std::fabs(ng) < norm) {
                x = nx;
                y = ny;
                accepted = true;
                break;
            }
            damping *= 0.5;
        }
        if (!accepted) return false;
    }
    return false;
}

std::string criticalNoteKey(const std::string& code) {
    if (code == "saddle") return "step.note.a_critical_point_is_a_saddle";
    if (code == "stable_node") return "step.note.a_critical_point_is_a_stable_node";
    if (code == "unstable_node") return "step.note.a_critical_point_is_an_unstable_node";
    if (code == "stable_degenerate_node")
        return "step.note.a_critical_point_is_a_stable_degenerate_node";
    if (code == "unstable_degenerate_node")
        return "step.note.a_critical_point_is_an_unstable_degenerate_node";
    if (code == "center") return "step.note.a_critical_point_is_a_centre";
    if (code == "stable_spiral") return "step.note.a_critical_point_is_a_stable_spiral";
    if (code == "unstable_spiral")
        return "step.note.a_critical_point_is_an_unstable_spiral";
    return "step.note.the_linearisation_is_not_hyperbolic";
}

Result criticalPoints(const TopicRequest& req, bool en) {
    (void)en;
    Result r;
    baseId(r, "topic", "critical_points", "x");
    const double xmin = req.number("xmin", -1.0);
    const double xmax = req.number("xmax", 2.0);
    const double ymin = req.number("ymin", -1.0);
    const double ymax = req.number("ymax", 2.0);
    if (!std::isfinite(xmin) || !std::isfinite(xmax) || !std::isfinite(ymin) ||
        !std::isfinite(ymax) || xmax - xmin <= 1e-9 || ymax - ymin <= 1e-9 ||
        std::fabs(xmin) > 1e6 || std::fabs(xmax) > 1e6 || std::fabs(ymin) > 1e6 ||
        std::fabs(ymax) > 1e6) {
        failCode(r, "bad_bounds");
        return r;
    }

    Ex f, g;
    try {
        f = parseExpr(req.text("f", "x - x^2 - x*y"));
        g = parseExpr(req.text("g", "y*x - 0.5*y"));
    } catch (const std::exception& e) {
        failFrom(r, e, "critical points");
        return r;
    }
    for (const Ex* expression : {&f, &g}) {
        const std::string unknown = unknownFunction(*expression);
        if (!unknown.empty()) {
            r.ok = false;
            r.verified = false;
            r.errorCode = "unknown_function";
            r.errorDetail = "unknown function: " + unknown;
            return r;
        }
    }

    const double span = std::max(xmax - xmin, ymax - ymin);
    const double sampleX[3] = {xmin + 0.37 * (xmax - xmin),
                               xmin + 0.61 * (xmax - xmin),
                               xmin + 0.83 * (xmax - xmin)};
    const double sampleY[3] = {ymin + 0.41 * (ymax - ymin),
                               ymin + 0.72 * (ymax - ymin),
                               ymin + 0.29 * (ymax - ymin)};
    for (int i = 0; i < 3; ++i) {
        double value = 0.0;
        if (!evalBivariate(f, sampleX[i], sampleY[i], value) ||
            !evalBivariate(g, sampleX[i], sampleY[i], value)) {
            failCode(r, "not_evaluable");
            return r;
        }
    }

    const Ex fx = diff(f, "x");
    const Ex fy = diff(f, "y");
    const Ex gx = diff(g, "x");
    const Ex gy = diff(g, "y");
    for (const Ex* expression : {&fx, &fy, &gx, &gy}) {
        double value = 0.0;
        if (!evalBivariate(*expression, sampleX[0], sampleY[0], value)) {
            failCode(r, "not_evaluable");
            return r;
        }
    }

    std::vector<PlanarPoint> points;
    const int grid = 13;
    const double mergeTolerance = 1e-6 * (1.0 + span);
    for (int i = 0; i < grid; ++i) {
        for (int j = 0; j < grid; ++j) {
            const double startX = xmin + (xmax - xmin) * i / (grid - 1);
            const double startY = ymin + (ymax - ymin) * j / (grid - 1);
            PlanarPoint candidate;
            if (!newtonCritical(f, g, fx, fy, gx, gy, startX, startY, xmin, xmax,
                                ymin, ymax, candidate))
                continue;
            if (candidate.x < xmin - mergeTolerance || candidate.x > xmax + mergeTolerance ||
                candidate.y < ymin - mergeTolerance || candidate.y > ymax + mergeTolerance)
                continue;
            bool duplicate = false;
            for (const PlanarPoint& other : points) {
                if (std::hypot(candidate.x - other.x, candidate.y - other.y) <=
                    mergeTolerance) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) points.push_back(candidate);
        }
    }
    std::sort(points.begin(), points.end(), [](const PlanarPoint& a, const PlanarPoint& b) {
        if (std::fabs(a.x - b.x) > 1e-9) return a.x < b.x;
        return a.y < b.y;
    });
    const size_t limit = 12;
    if (points.size() > limit) points.resize(limit);
    if (points.empty()) {
        failCode(r, "no_critical_points");
        return r;
    }

    for (PlanarPoint& point : points) {
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        if (!evalBivariate(fx, point.x, point.y, j11) ||
            !evalBivariate(fy, point.x, point.y, j12) ||
            !evalBivariate(gx, point.x, point.y, j21) ||
            !evalBivariate(gy, point.x, point.y, j22)) {
            failCode(r, "not_evaluable");
            return r;
        }
        point.portrait = classifyLinearPortrait(j11, j12, j21, j22);
    }

    std::string systemText = "x' = " + toPretty(f) + ",  y' = " + toPretty(g);
    std::string jacobianText = "J = [[" + toPretty(fx) + ", " + toPretty(fy) + "], [" +
                               toPretty(gx) + ", " + toPretty(gy) + "]]";
    r.normalized = Sym(systemText);
    r.order = 1;
    r.typeId = "critical_points";

    std::string pointList;
    std::string summary;
    for (size_t i = 0; i < points.size(); ++i) {
        const std::string label =
            "P" + std::to_string(i + 1) + " = (" + numStr(points[i].x) + ", " +
            numStr(points[i].y) + ")";
        if (i) {
            pointList += ",  ";
            summary += ";  ";
        }
        pointList += label;
        summary += label + ": " + portraitName(points[i].portrait.code);
    }
    r.solution = Sym(summary);

    addStep(r, "step.title.write_the_planar_autonomous_system", Sym(systemText),
            "step.note.critical_points_are_where_both_velocity_components_vanish");
    addStep(r, "step.title.compute_the_jacobian", Sym(jacobianText),
            "step.note.the_jacobian_collects_the_partial_derivatives_for_linearisation");
    addStep(r, "step.title.find_the_critical_points", Sym(pointList),
            "step.note.critical_points_found_in_the_box", 
            "{\"n\":" + std::to_string(points.size()) + "}");

    for (size_t i = 0; i < points.size(); ++i) {
        const PlanarPoint& point = points[i];
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        evalBivariate(fx, point.x, point.y, j11);
        evalBivariate(fy, point.x, point.y, j12);
        evalBivariate(gx, point.x, point.y, j21);
        evalBivariate(gy, point.x, point.y, j22);
        const std::string math =
            "J = [[" + numStr(j11) + ", " + numStr(j12) + "], [" + numStr(j21) + ", " +
            numStr(j22) + "]],  " + eigenPairText(point.portrait);
        addStep(r, "step.title.critical_point_at",
                Sym("P" + std::to_string(i + 1) + " = (" + numStr(point.x) + ", " +
                    numStr(point.y) + ")"),
                criticalNoteKey(point.portrait.code),
                "{\"x\":" + numStr(point.x) + ",\"y\":" + numStr(point.y) + "}", math);
    }

    double residualF = 0.0, residualG = 0.0;
    for (const PlanarPoint& point : points) {
        double fv = 0.0, gv = 0.0;
        evalBivariate(f, point.x, point.y, fv);
        evalBivariate(g, point.x, point.y, gv);
        residualF = std::max(residualF, std::fabs(fv));
        residualG = std::max(residualG, std::fabs(gv));
    }
    addCheck(r, "check.every_critical_point_satisfies_the_system",
             residualF <= 1e-7 && residualG <= 1e-7, "", "",
             "max |f| = " + numStr(residualF) + ", max |g| = " + numStr(residualG));

    double worstDerivative = 0.0;
    for (const PlanarPoint& point : points) {
        const double hx = 1e-6 * std::max(1.0, std::fabs(point.x));
        const double hy = 1e-6 * std::max(1.0, std::fabs(point.y));
        double fpx = 0.0, fmx = 0.0, fpy = 0.0, fmy = 0.0;
        double gpx = 0.0, gmx = 0.0, gpy = 0.0, gmy = 0.0;
        if (!evalBivariate(f, point.x + hx, point.y, fpx) ||
            !evalBivariate(f, point.x - hx, point.y, fmx) ||
            !evalBivariate(f, point.x, point.y + hy, fpy) ||
            !evalBivariate(f, point.x, point.y - hy, fmy) ||
            !evalBivariate(g, point.x + hx, point.y, gpx) ||
            !evalBivariate(g, point.x - hx, point.y, gmx) ||
            !evalBivariate(g, point.x, point.y + hy, gpy) ||
            !evalBivariate(g, point.x, point.y - hy, gmy)) {
            worstDerivative = std::numeric_limits<double>::infinity();
            break;
        }
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        evalBivariate(fx, point.x, point.y, j11);
        evalBivariate(fy, point.x, point.y, j12);
        evalBivariate(gx, point.x, point.y, j21);
        evalBivariate(gy, point.x, point.y, j22);
        const double fd11 = (fpx - fmx) / (2.0 * hx);
        const double fd12 = (fpy - fmy) / (2.0 * hy);
        const double fd21 = (gpx - gmx) / (2.0 * hx);
        const double fd22 = (gpy - gmy) / (2.0 * hy);
        const double scale = 1.0 + std::fabs(j11) + std::fabs(j12) + std::fabs(j21) +
                             std::fabs(j22);
        worstDerivative = std::max(
            {worstDerivative, std::fabs(fd11 - j11) / scale, std::fabs(fd12 - j12) / scale,
             std::fabs(fd21 - j21) / scale, std::fabs(fd22 - j22) / scale});
    }
    addCheck(r, "check.the_jacobian_matches_finite_differences",
             worstDerivative <= 1e-5, "", "",
             "max relative Jacobian error = " + numStr(worstDerivative));

    bool classificationsOk = true;
    for (const PlanarPoint& point : points) {
        double j11 = 0.0, j12 = 0.0, j21 = 0.0, j22 = 0.0;
        evalBivariate(fx, point.x, point.y, j11);
        evalBivariate(fy, point.x, point.y, j12);
        evalBivariate(gx, point.x, point.y, j21);
        evalBivariate(gy, point.x, point.y, j22);
        const LinearPortrait check = classifyLinearPortrait(j11, j12, j21, j22);
        if (portraitFamily(check.code) != portraitFamily(point.portrait.code))
            classificationsOk = false;
    }
    addCheck(r, "check.every_classification_matches_the_eigenvalues",
             classificationsOk, "", "",
             std::to_string(points.size()) + " critical point(s) checked");
    return r;
}

} // namespace topics_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif

} // namespace ode
