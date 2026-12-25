// infinit — geometry topic dispatcher.
// SPDX-License-Identifier: Apache-2.0
#include "geometry/geometry.hpp"

#include "geometry/geom_math.hpp"

#include <array>
#include <exception>
#include <string_view>

namespace ode {
namespace {

using GeomHandler = Result (*)(const TopicRequest&);

struct GeomRoute {
    std::string_view id;
    GeomHandler fn;
};

// Populated incrementally as each phase's workbenches are implemented.
constexpr std::array<GeomRoute, 42> kGeomRoutes{{
    {"geom_line_2d", geomLine2dTopic},
    {"geom_triangle_solver", geomTriangleSolverTopic},
    {"geom_triangle_centers", geomTriangleCentersTopic},
    {"geom_circle_theorems", geomCircleTheoremsTopic},
    {"geom_polygon_metrics", geomPolygonMetricsTopic},
    {"geom_similarity_ratios", geomSimilarityRatiosTopic},
    {"geom_solids_3d", geomSolids3dTopic},
    {"geom_vectors_3d", geomVectors3dTopic},
    {"geom_line_plane_3d", geomLinePlane3dTopic},
    {"geom_sphere_3d", geomSphere3dTopic},
    {"geom_coords_convert", geomCoordsConvertTopic},
    {"geom_curve_2d_diff", geomCurve2dDiffTopic},
    {"geom_osculating_evolute", geomOsculatingEvoluteTopic},
    {"geom_frenet_3d", geomFrenet3dTopic},
    {"geom_arc_reparam", geomArcReparamTopic},
    {"geom_isoclines", geomIsoclinesTopic},
    {"geom_phase_geometry", geomPhaseGeometryTopic},
    {"geom_transform_2d", geomTransform2dTopic},
    {"geom_transform_3d", geomTransform3dTopic},
    {"geom_conic_classify", geomConicClassifyTopic},
    {"geom_conic_properties", geomConicPropertiesTopic},
    {"geom_quadric_classify", geomQuadricClassifyTopic},
    {"geom_quadratic_form", geomQuadraticFormTopic},
    {"geom_least_squares_fit", geomLeastSquaresFitTopic},
    {"geom_surface_tangent", geomSurfaceTangentTopic},
    {"geom_first_fundamental", geomFirstFundamentalTopic},
    {"geom_second_fundamental", geomSecondFundamentalTopic},
    {"geom_surface_curvature", geomSurfaceCurvatureTopic},
    {"geom_surface_curves", geomSurfaceCurvesTopic},
    {"geom_christoffel", geomChristoffelTopic},
    {"geom_geodesics", geomGeodesicsTopic},
    {"geom_global_surface", geomGlobalSurfaceTopic},
    {"geom_riemann_metric", geomRiemannMetricTopic},
    {"geom_projective_2d", geomProjective2dTopic},
    {"geom_barycentric", geomBarycentricTopic},
    {"geom_resultant_elim", geomResultantElimTopic},
    {"geom_bezier_spline", geomBezierSplineTopic},
    {"geom_voronoi_delaunay", geomVoronoiDelaunayTopic},
    {"geom_polygon_clip", geomPolygonClipTopic},
    {"geom_convex_hull", geomConvexHullTopic},
    {"geom_mesh_simplify", geomMeshSimplifyTopic},
    {"geom_complex_plane", geomComplexPlaneTopic},
}};

}  // namespace

Result solveGeometryTopic(const TopicRequest& req) {
    for (const auto& route : kGeomRoutes) {
        if (!route.fn || req.topic != route.id) continue;
        Result r;
        try {
            r = route.fn(req);
        } catch (const std::exception& e) {
            r.mode = "topic";
            r.typeId = req.topic;
            r.engine = "native";
            setCodedFailure(r, e, req.topic);
        }
        syncVerified(r);
        return r;
    }

    Result unknown;
    unknown.ok = false;
    unknown.verified = false;
    unknown.mode = "topic";
    unknown.typeId = req.topic;
    unknown.engine = "native";
    unknown.errorCode = "unknown_topic";
    unknown.errorDetail = req.topic;
    return unknown;
}

}  // namespace ode
