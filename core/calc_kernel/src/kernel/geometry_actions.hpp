// infinit — calculator/notebook geometry action ids.
// SPDX-License-Identifier: Apache-2.0
//
// One list feeds the action registry, the human parser's identifier guard and
// the workbench bridge.  The discrete-probability `geom_pmf` and `geom_cdf`
// actions are deliberately not here: a broad `geom_*` prefix would hand them
// to the geometry workbenches.
#pragma once

#include <cctype>
#include <cstddef>
#include <string_view>
#include <array>

namespace calc_kernel::detail {

inline constexpr std::array<std::string_view, 42> kGeometryActionNames = {
    "geom_line_2d",
    "geom_triangle_solver",
    "geom_triangle_centers",
    "geom_circle_theorems",
    "geom_polygon_metrics",
    "geom_similarity_ratios",
    "geom_solids_3d",
    "geom_vectors_3d",
    "geom_line_plane_3d",
    "geom_sphere_3d",
    "geom_coords_convert",
    "geom_curve_2d_diff",
    "geom_osculating_evolute",
    "geom_frenet_3d",
    "geom_arc_reparam",
    "geom_isoclines",
    "geom_phase_geometry",
    "geom_transform_2d",
    "geom_transform_3d",
    "geom_conic_classify",
    "geom_conic_properties",
    "geom_quadric_classify",
    "geom_quadratic_form",
    "geom_least_squares_fit",
    "geom_surface_tangent",
    "geom_first_fundamental",
    "geom_second_fundamental",
    "geom_surface_curvature",
    "geom_surface_curves",
    "geom_christoffel",
    "geom_geodesics",
    "geom_global_surface",
    "geom_riemann_metric",
    "geom_projective_2d",
    "geom_barycentric",
    "geom_resultant_elim",
    "geom_bezier_spline",
    "geom_voronoi_delaunay",
    "geom_polygon_clip",
    "geom_convex_hull",
    "geom_mesh_simplify",
    "geom_complex_plane",
};

inline bool isGeometryAction(std::string_view name) {
    for (const auto candidate : kGeometryActionNames) {
        if (candidate.size() != name.size()) continue;
        bool same = true;
        for (std::size_t i = 0; i < name.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(candidate[i])) !=
                std::tolower(static_cast<unsigned char>(name[i]))) {
                same = false;
                break;
            }
        }
        if (same) return true;
    }
    return false;
}

}  // namespace calc_kernel::detail
