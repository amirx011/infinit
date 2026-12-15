// Infinit Lab — JSON API request handling: graph_json implementation.
// SPDX-License-Identifier: Apache-2.0

#include "api/internal.hpp"

using namespace api_detail;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility push(hidden)
#endif

namespace api_detail {

std::string graphError(const std::string& mode, const std::string& error) {
    return "{\"ok\":false,\"mode\":" + q(mode) + ",\"error\":" + q(error) + "}";
}

std::string graphResultJson(const JVal& req, const std::string& mode) {
    if (mode == "sample") {
        const auto sample = ode::sampleFunction(
            req.str("input"), req.str("x", "x"), numberArg(req, "xmin", -10.0),
            numberArg(req, "xmax", 10.0), intArg(req, "samples", 600, 2, 20000),
            constantsFrom(req));
        if (!sample.ok) return graphError(mode, sample.error);
        return "{\"ok\":true,\"mode\":\"sample\",\"xs\":" + numArrayJson(sample.xs) +
               ",\"ys\":" + numArrayJson(sample.ys) + "}";
    }
    if (mode == "domain") {
        const auto report = ode::analyseDomain(
            req.str("input"), req.str("x", "x"), numberArg(req, "xmin", -10.0),
            numberArg(req, "xmax", 10.0), intArg(req, "samples", 2401, 2, 20000));
        if (!report.ok) return graphError(mode, report.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"domain\",\"kind\":" << q(report.kind)
          << ",\"domain\":" << intervalArrayJson(report.domain)
          << ",\"range\":" << intervalArrayJson(report.range)
          << ",\"holes\":" << numArrayJson(report.holes)
          << ",\"asymptotes\":" << numArrayJson(report.asymptotes)
          << ",\"range_holes\":" << numArrayJson(report.rangeHoles)
          << ",\"range_unbounded_below\":"
          << (report.rangeUnboundedBelow ? "true" : "false")
          << ",\"range_unbounded_above\":"
          << (report.rangeUnboundedAbove ? "true" : "false")
          << ",\"split_at_zero\":" << (report.splitAtZero ? "true" : "false")
          << ",\"xs\":" << numArrayJson(report.xs)
          << ",\"ys\":" << numArrayJson(report.ys) << "}";
        return o.str();
    }
    if (mode == "field") {
        std::vector<std::pair<double, double>> ics;
        if (const JVal* arr = req.get("ics")) {
            if (arr->kind == JVal::Arr) {
                for (const auto& v : arr->arr) {
                    if (v.kind == JVal::Arr && v.arr.size() >= 2 &&
                        v.arr[0].kind == JVal::Num && v.arr[1].kind == JVal::Num) {
                        ics.emplace_back(v.arr[0].n, v.arr[1].n);
                    }
                }
            }
        }
        const auto field = ode::analyseField(
            req.str("input"), req.str("x", "x"), req.str("y", "y"),
            numberArg(req, "xmin", -6.0), numberArg(req, "xmax", 6.0),
            numberArg(req, "ymin", -6.0), numberArg(req, "ymax", 6.0),
            intArg(req, "cols", 21, 1, 200), intArg(req, "rows", 21, 1, 200),
            intArg(req, "curves", 6, 0, 50), ics);
        if (!field.ok) return graphError(mode, field.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"field\",\"rhs\":" << q(field.rhs)
          << ",\"rhs_latex\":" << q(ode::toLatexText(field.rhs))
          << ",\"xmin\":" << numJson(field.xmin) << ",\"xmax\":" << numJson(field.xmax)
          << ",\"ymin\":" << numJson(field.ymin) << ",\"ymax\":" << numJson(field.ymax)
          << ",\"cols\":" << field.cols << ",\"rows\":" << field.rows << ",\"slopes\":[";
        for (int r = 0; r < field.rows; ++r) {
            if (r) o << ",";
            o << "[";
            for (int c = 0; c < field.cols; ++c) {
                if (c) o << ",";
                o << numJson(field.slopes[(size_t)r * field.cols + c]);
            }
            o << "]";
        }
        o << "],\"curves\":[";
        for (size_t i = 0; i < field.curves.size(); ++i) {
            if (i) o << ",";
            const auto& curve = field.curves[i];
            o << "{\"ic_x\":" << numJson(curve.icX) << ",\"ic_y\":" << numJson(curve.icY)
              << ",\"xs\":" << numArrayJson(curve.xs)
              << ",\"ys\":" << numArrayJson(curve.ys) << "}";
        }
        o << "]}";
        return o.str();
    }
    if (mode == "ode_trajectory") {
        std::vector<ode::TrajectorySeed> seeds;
        if (const JVal* arr = req.get("ics")) {
            if (arr->kind == JVal::Arr) {
                for (const auto& v : arr->arr) {
                    if (v.kind == JVal::Arr && v.arr.size() >= 3 &&
                        v.arr[0].kind == JVal::Num && v.arr[1].kind == JVal::Num &&
                        v.arr[2].kind == JVal::Num) {
                        seeds.push_back({v.arr[0].n, v.arr[1].n, v.arr[2].n});
                    }
                }
            }
        }
        const auto traj = ode::analyseTrajectory(
            req.str("input"), req.str("x", "x"), req.str("y", "y"),
            numberArg(req, "xmin", -6.0), numberArg(req, "xmax", 6.0),
            intArg(req, "curves", 6, 0, 50), seeds);
        if (!traj.ok) return graphError(mode, traj.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"ode_trajectory\",\"rhs\":" << q(traj.rhs)
          << ",\"rhs_latex\":" << q(ode::toLatexText(traj.rhs))
          << ",\"order\":" << traj.order
          << ",\"xmin\":" << numJson(traj.xmin) << ",\"xmax\":" << numJson(traj.xmax)
          << ",\"curves\":[";
        for (size_t i = 0; i < traj.curves.size(); ++i) {
            if (i) o << ",";
            const auto& curve = traj.curves[i];
            o << "{\"x0\":" << numJson(curve.icX) << ",\"y0\":" << numJson(curve.icY)
              << ",\"xs\":" << numArrayJson(curve.xs)
              << ",\"ys\":" << numArrayJson(curve.ys) << "}";
        }
        o << "]}";
        return o.str();
    }
    if (mode == "surface") {
        const auto surf = ode::sampleSurface(
            req.str("input"), req.str("x", "x"), req.str("y", "y"),
            numberArg(req, "xmin", -4.0), numberArg(req, "xmax", 4.0),
            numberArg(req, "ymin", -4.0), numberArg(req, "ymax", 4.0),
            intArg(req, "nx", 48, 1, 200), intArg(req, "ny", 48, 1, 200));
        if (!surf.ok) return graphError(mode, surf.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"surface\",\"xmin\":" << numJson(surf.xmin)
          << ",\"xmax\":" << numJson(surf.xmax) << ",\"ymin\":" << numJson(surf.ymin)
          << ",\"ymax\":" << numJson(surf.ymax) << ",\"nx\":" << surf.nx
          << ",\"ny\":" << surf.ny << ",\"zs\":[";
        for (int r = 0; r < surf.ny; ++r) {
            if (r) o << ",";
            o << "[";
            for (int c = 0; c < surf.nx; ++c) {
                if (c) o << ",";
                o << numJson(surf.zs[(size_t)r * surf.nx + c]);
            }
            o << "]";
        }
        o << "]}";
        return o.str();
    }
    if (mode == "implicit_3d") {
        const auto mesh = ode::buildImplicit3DMesh(
            req.str("input"), req.str("x", "x"), req.str("y", "y"), req.str("z", "z"),
            numberArg(req, "xmin", -4.0), numberArg(req, "xmax", 4.0),
            numberArg(req, "ymin", -4.0), numberArg(req, "ymax", 4.0),
            numberArg(req, "zmin", -4.0), numberArg(req, "zmax", 4.0),
            intArg(req, "n", 32, 1, 200), intArg(req, "max_triangles", 16000, 1, 200000));
        if (!mesh.ok) return graphError(mode, mesh.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"implicit_3d\""
          << ",\"xmin\":" << numJson(mesh.xmin) << ",\"xmax\":" << numJson(mesh.xmax)
          << ",\"ymin\":" << numJson(mesh.ymin) << ",\"ymax\":" << numJson(mesh.ymax)
          << ",\"zmin\":" << numJson(mesh.zmin) << ",\"zmax\":" << numJson(mesh.zmax)
          << ",\"nx\":" << mesh.nx << ",\"ny\":" << mesh.ny << ",\"nz\":" << mesh.nz
          << ",\"capped\":" << (mesh.capped ? "true" : "false")
          << ",\"vertices\":" << numArrayJson(mesh.vertices)
          << ",\"normals\":" << numArrayJson(mesh.normals)
          << ",\"indices\":[";
        for (size_t i = 0; i < mesh.indices.size(); ++i) {
            if (i) o << ",";
            o << mesh.indices[i];
        }
        o << "],\"vertex_count\":" << (mesh.vertices.size() / 3)
          << ",\"triangle_count\":" << (mesh.indices.size() / 3) << "}";
        return o.str();
    }
    if (mode == "curve_3d") {
        const auto curve = ode::buildCurve3D(
            req.str("input"), req.str("y_expr"), req.str("z_expr"),
            req.str("var", "t"), numberArg(req, "t0", 0.0),
            numberArg(req, "t1", 2.0 * 3.14159265358979323846),
            intArg(req, "samples", 240, 2, 20000));
        if (!curve.ok) return graphError(mode, curve.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"curve_3d\""
          << ",\"xmin\":" << numJson(curve.xmin) << ",\"xmax\":" << numJson(curve.xmax)
          << ",\"ymin\":" << numJson(curve.ymin) << ",\"ymax\":" << numJson(curve.ymax)
          << ",\"zmin\":" << numJson(curve.zmin) << ",\"zmax\":" << numJson(curve.zmax)
          << ",\"curves\":[";
        for (size_t i = 0; i < curve.curves.size(); ++i) {
            if (i) o << ",";
            const auto& series = curve.curves[i];
            o << "{\"role\":" << q(series.role)
              << ",\"numeric_only\":" << (series.numericOnly ? "true" : "false")
              << ",\"ts\":" << numArrayJson(series.ts)
              << ",\"xs\":" << numArrayJson(series.xs)
              << ",\"ys\":" << numArrayJson(series.ys)
              << ",\"zs\":" << numArrayJson(series.zs) << "}";
        }
        const size_t points = curve.curves.empty() ? 0 : curve.curves[0].xs.size();
        o << "],\"point_count\":" << points << "}";
        return o.str();
    }
    if (mode == "param_surface_3d") {
        const auto mesh = ode::buildParamSurface3D(
            req.str("input"), req.str("y_expr"), req.str("z_expr"),
            req.str("u", "u"), req.str("v", "v"),
            numberArg(req, "u0", 0.0),
            numberArg(req, "u1", 2.0 * 3.14159265358979323846),
            numberArg(req, "v0", 0.0),
            numberArg(req, "v1", 2.0 * 3.14159265358979323846),
            intArg(req, "nu", 32, 1, 200), intArg(req, "nv", 32, 1, 200),
            req.boolean("curvature", false));
        if (!mesh.ok) return graphError(mode, mesh.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"param_surface_3d\""
          << ",\"xmin\":" << numJson(mesh.xmin) << ",\"xmax\":" << numJson(mesh.xmax)
          << ",\"ymin\":" << numJson(mesh.ymin) << ",\"ymax\":" << numJson(mesh.ymax)
          << ",\"zmin\":" << numJson(mesh.zmin) << ",\"zmax\":" << numJson(mesh.zmax)
          << ",\"nu\":" << mesh.nu << ",\"nv\":" << mesh.nv
          << ",\"u_closed\":" << (mesh.uClosed ? "true" : "false")
          << ",\"v_closed\":" << (mesh.vClosed ? "true" : "false")
          << ",\"vertices\":" << numArrayJson(mesh.vertices)
          << ",\"normals\":" << numArrayJson(mesh.normals)
          << ",\"indices\":[";
        for (size_t i = 0; i < mesh.indices.size(); ++i) {
            if (i) o << ",";
            o << mesh.indices[i];
        }
        o << "],\"vertex_count\":" << (mesh.vertices.size() / 3)
          << ",\"triangle_count\":" << (mesh.indices.size() / 3);
        if (mesh.curvatureNumeric) {
            o << ",\"curvature_numeric\":true"
              << ",\"gaussian_curvature\":"
              << numArrayJson(mesh.gaussianCurvature)
              << ",\"mean_curvature\":"
              << numArrayJson(mesh.meanCurvature);
        }
        o << "}";
        return o.str();
    }
    if (mode == "geom_scene_2d") {
        std::map<std::string, std::string> values;
        static const char* const kSceneKeys[] = {
            "scene", "form", "x", "y", "z", "r", "var", "at", "t0", "t1",
            "samples", "p", "q", "f", "g", "a", "b", "c", "d",
            "xmin", "xmax", "ymin", "ymax", "grid",
            "field_f", "field_p", "field_q",
            "a1", "b1", "c1", "a2", "b2", "c2", "x0", "y0",
            "x1", "y1", "x2", "y2", "x3", "y3",
            "x4", "y4", "x5", "y5", "x6", "y6", "x7", "y7",
            "x8", "y8", "x9", "y9", "x10", "y10", "x11", "y11",
            "x12", "y12", "n", "px", "py", "m",
            "h1", "k1", "r1", "h2", "k2", "r2", "h3", "k3", "r3"};
        for (const char* key : kSceneKeys) {
            const JVal* v = req.get(key);
            if (!v) continue;
            if (v->kind == JVal::Str) {
                values[key] = v->s;
            } else if (v->kind == JVal::Num) {
                std::ostringstream num;
                num << v->n;
                values[key] = num.str();
            }
        }
        const auto scene = ode::buildGeomScene2D(values);
        if (!scene.ok) return graphError(mode, scene.error);
        std::ostringstream o;
        o << "{\"ok\":true,\"mode\":\"geom_scene_2d\""
          << ",\"xmin\":" << numJson(scene.xmin)
          << ",\"xmax\":" << numJson(scene.xmax)
          << ",\"ymin\":" << numJson(scene.ymin)
          << ",\"ymax\":" << numJson(scene.ymax)
          << ",\"prims\":[";
        for (size_t i = 0; i < scene.prims.size(); ++i) {
            if (i) o << ",";
            const auto& p = scene.prims[i];
            const char* kind = p.kind == ode::GeomPrim2D::Kind::Line
                                   ? "line"
                                   : (p.kind == ode::GeomPrim2D::Kind::Segment
                                          ? "segment"
                                          : (p.kind ==
                                                     ode::GeomPrim2D::Kind::Circle
                                                 ? "circle"
                                                 : "point"));
            o << "{\"kind\":\"" << kind << "\",\"role\":" << q(p.role)
              << ",\"dashed\":" << (p.dashed ? "true" : "false");
            if (p.kind == ode::GeomPrim2D::Kind::Line) {
                o << ",\"a\":" << numJson(p.a) << ",\"b\":" << numJson(p.b)
                  << ",\"c\":" << numJson(p.c);
            } else if (p.kind == ode::GeomPrim2D::Kind::Segment) {
                o << ",\"x\":" << numJson(p.x) << ",\"y\":" << numJson(p.y)
                  << ",\"x2\":" << numJson(p.x2) << ",\"y2\":" << numJson(p.y2);
            } else if (p.kind == ode::GeomPrim2D::Kind::Circle) {
                o << ",\"x\":" << numJson(p.x) << ",\"y\":" << numJson(p.y)
                  << ",\"r\":" << numJson(p.r);
            } else {
                o << ",\"x\":" << numJson(p.x) << ",\"y\":" << numJson(p.y);
            }
            o << "}";
        }
        o << "]}";
        return o.str();
    }
    return graphError(mode, "Unknown graph mode");
}

} // namespace api_detail

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC visibility pop
#endif
