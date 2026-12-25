# Translation gaps

The source catalogue is `app/assets/i18n/en.json`; `fa.json` is complete. The
four fallback catalogues never show a raw key because missing values resolve to
English, but they lag in two ways, both measured by
`python/tests/test_i18n_guard.py`:

1. **Keys added by the recent work** are absent, and the app falls back to the
   English value. There are 2,037 such keys today (8,148 strings over four
   catalogues); they are listed at the end of this file.
2. **Older sentences are still English words in a translated file.** The four
   catalogues translate the main UI, but 1,828 to 1,874 sentences each are
   byte-for-byte English: solver steps, theorem statements, check descriptions
   and many field descriptions. That is 7,408 strings in total, recorded per
   language in `i18n_english_fallback_baseline.txt`.

Nothing is broken by (2): the sentence is correct English and the interface
still works. It is a language-coverage gap, not a wrong answer. The guard
(`python/tests/test_i18n_guard.py`) fails if the number grows, so no new
untranslated string can sneak in; translating one lowers the baseline.

## Fully translated

- `en.json` — source language (5,916 keys).
- `fa.json` — Persian, written register, complete and checked by the L0/L1
  guard. It keeps three English labels on purpose: the proper noun `LaTeX` and
  the solver names `BiCGSTAB` and `GMRES`.

## English prose per catalogue

| Catalogue | Keys | Missing keys | English sentences |
| --- | ---: | ---: | ---: |
| `de` | 3,879 | 2,037 | 1,864 |
| `es` | 3,879 | 2,037 | 1,842 |
| `fr` | 3,879 | 2,037 | 1,874 |
| `ru` | 3,879 | 2,037 | 1,828 |

The shape is the same in every one of them (counts from `de`): solver steps,
UI descriptions, ODE notes, topic notes, error sentences,
theorem statements, check descriptions, scanner labels, curriculum notes and
smaller groups. The geometry tool pages and the global surface module add
topic, field, choice, step, check, warning and error strings to the same
groups.

The 2,037 missing keys are the work of recent UI work: shell, the calculator
input, result actions, method names and reasons, curriculum topics, Persian
numerals and the geometry campaign tool pages. They are listed
below; the parity test (`app/test/i18n_parity_test.dart`) fails if a missing
key is not on this page, or if a key listed here is no longer missing.

## Complete list

Every key below is present in `en.json` and `fa.json` and awaiting the other
four catalogues. The parity test (`app/test/i18n_parity_test.dart`) fails if a
missing key is not on this page, or if a key listed here is no longer missing.

`scan.board_unreadable` `scan.low_confidence` `scan.matrix.paste`
`scan.read_by.template` `scan.result.not_found` `ui.about.app_licence`
`ui.about.engine` `ui.about.engine_missing` `ui.about.privacy_body`
`ui.about.privacy_title` `ui.about.tagline`
`ui.about.version`
`ui.add_to_favorites` `ui.all_areas` `ui.all_modules` `ui.answer_appears_here`
`ui.approximate_rk4` `ui.area.applications` `ui.area.applications.blurb` `ui.area.calculus`
`ui.area.calculus.blurb` `ui.area.de` `ui.area.de.blurb` `ui.area.geometry`
`ui.area.geometry.blurb` `ui.area.linalg` `ui.area.linalg.blurb` `ui.areas` `ui.ask_scan`
`ui.ask_write`
`ui.check_by_substitution` `ui.clear_favorites` `ui.clear_input_shortcut`
`ui.collapse_all` `ui.copy_answer` `ui.copy_latex`
`ui.could_not_draw_the_plot` `ui.data` `ui.data_subtitle` `ui.delete` `ui.edit_input`
`ui.engine_timed_out`
`ui.expand_all`
`ui.families` `ui.favorite_count` `ui.favorite_problems` `ui.favorite_removed` `ui.favorites_cleared`
`ui.first_order_not_matched` `ui.focus_input_shortcut` `ui.graph` `ui.hide_keypad`
`ui.higher_order_not_matched` `ui.hint_check_syntax` `ui.hint_simplify_or_numeric`
`ui.hint_unsupported_family`
`ui.input_problem_decimal` `ui.input_problem_extra`
`ui.input_problem_trailing` `ui.input_problem_unclosed` `ui.keypad_calculus`
`ui.keypad_functions` `ui.keypad_letters` `ui.keypad_numbers` `ui.keypad_symbols`
`ui.licences_app` `ui.licences_font_note` `ui.licences_fonts`
`ui.licences_offline` `ui.licences_packages`
`ui.licences_packages_subtitle` `ui.licences_page_title` `ui.licences_subtitle`
`ui.licences_study` `ui.licences_study_note` `ui.licences_study_notice`
`ui.licences_view` `ui.method.bernoulli` `ui.method.cauchy_euler`
`ui.method.characteristic_equation` `ui.method.clairaut` `ui.method.direct_integration`
`ui.method.exact` `ui.method.homogeneous_substitution` `ui.method.implicit`
`ui.method.integrating_factor` `ui.method.lagrange` `ui.method.linear_substitution`
`ui.method.numeric` `ui.method.reduction_of_order` `ui.method.rewrite` `ui.method.riccati`
`ui.method.runge_kutta` `ui.method.separable` `ui.method.special_function`
`ui.method.undetermined_coefficients` `ui.method.variation_of_parameters`
`ui.no_favorites_matches` `ui.no_favorites_yet`
`ui.numeric_graph_note` `ui.palette.catppuccin` `ui.palette.frost` `ui.palette.paper` `ui.persian_digits` `ui.persian_digits_subtitle` `ui.plot_timed_out`
`ui.preview` `ui.preview_unavailable` `ui.quick_areas`
`ui.remove_from_favorites`
`ui.save_problem` `ui.saved_problem` `ui.search_favorites` `ui.see_all` `ui.show_keypad` `ui.solve_shortcut` `ui.steps`
`ui.study_library` `ui.try_a_smaller_interval` `ui.try_again`
`ui.type_a_function_and_a_centre_and_solve` `ui.type_a_limit_and_solve`
`ui.type_a_problem_and_solve` `ui.type_a_series_and_solve` `ui.type_an_equation_and_solve`
`ui.type_an_integral_and_solve` `ui.undo` `ui.unknown_workbench` `ui.verified`
`ui.version_value` `ui.what_we_tried` `ui.why.bernoulli` `ui.why.cauchy_euler`
`ui.why.characteristic_equation` `ui.why.clairaut` `ui.why.constant` `ui.why.definite`
`ui.why.direct_integration` `ui.why.exact` `ui.why.expand` `ui.why.homogeneous_substitution`
`ui.why.implicit` `ui.why.integrating_factor` `ui.why.lagrange` `ui.why.linear_substitution`
`ui.why.numeric` `ui.why.parts` `ui.why.rational` `ui.why.reduction_of_order`
`ui.why.rewrite` `ui.why.riccati` `ui.why.runge_kutta` `ui.why.separable`
`ui.why.special_function` `ui.why.substitution` `ui.why.sum` `ui.why.table` `ui.why.trig`
`ui.why.undetermined_coefficients` `ui.why.variation_of_parameters`

`topic.geom_line_2d.title` `topic.geom_line_2d.blurb` `topic.geom_line_2d.field.a1.label` `topic.geom_line_2d.field.b1.label` `topic.geom_line_2d.field.c1.label` `topic.geom_line_2d.field.a2.label` `topic.geom_line_2d.field.b2.label` `topic.geom_line_2d.field.c2.label` `topic.geom_line_2d.field.x0.label` `topic.geom_line_2d.field.y0.label` `step.title.geom_write_line_equations` `step.title.geom_compute_line_determinant` `step.title.geom_intersection_point` `step.title.geom_distance_to_line` `step.title.geom_foot_of_perpendicular` `step.title.geom_reflection_point` `step.title.geom_angle_between_lines` `step.note.geom_second_line` `step.note.geom_det_zero_means_parallel_or_coincident` `step.note.geom_solved_by_cramers_rule` `step.note.geom_distance_formula` `step.note.geom_foot_formula` `step.note.geom_reflection_formula` `step.note.geom_angle_formula` `check.geom_point_on_first_line` `check.geom_point_on_second_line` `check.geom_foot_on_first_line` `check.geom_foot_is_perpendicular` `check.geom_foot_is_midpoint` `check.geom_reflection_is_symmetric` `error.geom_degenerate_line` `error.geom_parallel_lines` `error.geom_coincident_lines` `ui.type.geom_line_2d`

`topic.geom_triangle_solver.title` `topic.geom_triangle_solver.blurb` `topic.geom_triangle_solver.field.givens.label` `topic.geom_triangle_solver.field.a.label` `topic.geom_triangle_solver.field.b.label` `topic.geom_triangle_solver.field.c.label` `topic.geom_triangle_solver.field.alpha.label` `topic.geom_triangle_solver.field.beta.label` `topic.geom_triangle_solver.givens.sss` `topic.geom_triangle_solver.givens.sas` `topic.geom_triangle_solver.givens.asa` `topic.geom_triangle_solver.givens.aas` `topic.geom_triangle_solver.givens.ssa` `ui.type.geom_triangle_solver` `topic.geom_triangle_centers.title` `topic.geom_triangle_centers.blurb` `topic.geom_triangle_centers.field.x1.label` `topic.geom_triangle_centers.field.y1.label` `topic.geom_triangle_centers.field.x2.label` `topic.geom_triangle_centers.field.y2.label` `topic.geom_triangle_centers.field.x3.label` `topic.geom_triangle_centers.field.y3.label` `ui.type.geom_triangle_centers` `topic.geom_circle_theorems.title` `topic.geom_circle_theorems.blurb` `topic.geom_circle_theorems.field.h1.label` `topic.geom_circle_theorems.field.k1.label` `topic.geom_circle_theorems.field.r1.label` `topic.geom_circle_theorems.field.h2.label` `topic.geom_circle_theorems.field.k2.label` `topic.geom_circle_theorems.field.r2.label` `topic.geom_circle_theorems.field.h3.label` `topic.geom_circle_theorems.field.k3.label` `topic.geom_circle_theorems.field.r3.label` `topic.geom_circle_theorems.field.x0.label` `topic.geom_circle_theorems.field.y0.label` `ui.type.geom_circle_theorems` `topic.geom_polygon_metrics.title` `topic.geom_polygon_metrics.blurb` `topic.geom_polygon_metrics.field.n.label` `topic.geom_polygon_metrics.field.x1.label` `topic.geom_polygon_metrics.field.y1.label` `topic.geom_polygon_metrics.field.x2.label` `topic.geom_polygon_metrics.field.y2.label` `topic.geom_polygon_metrics.field.x3.label` `topic.geom_polygon_metrics.field.y3.label` `topic.geom_polygon_metrics.field.x4.label` `topic.geom_polygon_metrics.field.y4.label` `topic.geom_polygon_metrics.field.x5.label` `topic.geom_polygon_metrics.field.y5.label` `topic.geom_polygon_metrics.field.px.label` `topic.geom_polygon_metrics.field.py.label` `topic.geom_polygon_metrics.n.3` `topic.geom_polygon_metrics.n.4` `topic.geom_polygon_metrics.n.5` `ui.type.geom_polygon_metrics` `topic.geom_similarity_ratios.title` `topic.geom_similarity_ratios.blurb` `topic.geom_similarity_ratios.field.x1.label` `topic.geom_similarity_ratios.field.y1.label` `topic.geom_similarity_ratios.field.x2.label` `topic.geom_similarity_ratios.field.y2.label` `topic.geom_similarity_ratios.field.x3.label` `topic.geom_similarity_ratios.field.y3.label` `topic.geom_similarity_ratios.field.m.label` `topic.geom_similarity_ratios.field.n.label` `ui.type.geom_similarity_ratios` `topic.geom_solids_3d.title` `topic.geom_solids_3d.blurb` `topic.geom_solids_3d.field.solid.label` `topic.geom_solids_3d.field.solid.hint` `topic.geom_solids_3d.field.a.label` `topic.geom_solids_3d.field.b.label` `topic.geom_solids_3d.field.h.label` `topic.geom_solids_3d.field.r.label` `topic.geom_solids_3d.field.r1.label` `topic.geom_solids_3d.field.r2.label` `topic.geom_solids_3d.field.r_outer.label` `ui.type.geom_solids_3d` `topic.geom_vectors_3d.title` `topic.geom_vectors_3d.blurb` `topic.geom_vectors_3d.field.u1.label` `topic.geom_vectors_3d.field.u2.label` `topic.geom_vectors_3d.field.u3.label` `topic.geom_vectors_3d.field.v1.label` `topic.geom_vectors_3d.field.v2.label` `topic.geom_vectors_3d.field.v3.label` `topic.geom_vectors_3d.field.w1.label` `topic.geom_vectors_3d.field.w2.label` `topic.geom_vectors_3d.field.w3.label` `ui.type.geom_vectors_3d` `topic.geom_line_plane_3d.title` `topic.geom_line_plane_3d.blurb` `topic.geom_line_plane_3d.field.case.label` `topic.geom_line_plane_3d.field.x1.label` `topic.geom_line_plane_3d.field.y1.label` `topic.geom_line_plane_3d.field.z1.label` `topic.geom_line_plane_3d.field.x2.label` `topic.geom_line_plane_3d.field.y2.label` `topic.geom_line_plane_3d.field.z2.label` `topic.geom_line_plane_3d.field.x3.label` `topic.geom_line_plane_3d.field.y3.label` `topic.geom_line_plane_3d.field.z3.label` `topic.geom_line_plane_3d.field.nx.label` `topic.geom_line_plane_3d.field.ny.label` `topic.geom_line_plane_3d.field.nz.label` `topic.geom_line_plane_3d.field.lx.label` `topic.geom_line_plane_3d.field.ly.label` `topic.geom_line_plane_3d.field.lz.label` `topic.geom_line_plane_3d.field.dx.label` `topic.geom_line_plane_3d.field.dy.label` `topic.geom_line_plane_3d.field.dz.label` `topic.geom_line_plane_3d.field.mx.label` `topic.geom_line_plane_3d.field.my.label` `topic.geom_line_plane_3d.field.mz.label` `topic.geom_line_plane_3d.field.ex.label` `topic.geom_line_plane_3d.field.ey.label` `topic.geom_line_plane_3d.field.ez.label` `topic.geom_line_plane_3d.case.plane3points` `topic.geom_line_plane_3d.case.plane_normal` `topic.geom_line_plane_3d.case.plane2lines` `topic.geom_line_plane_3d.case.line_plane` `topic.geom_line_plane_3d.case.plane_plane` `topic.geom_line_plane_3d.case.skew` `ui.type.geom_line_plane_3d` `topic.geom_sphere_3d.title` `topic.geom_sphere_3d.blurb` `topic.geom_sphere_3d.field.case.label` `topic.geom_sphere_3d.field.d.label` `topic.geom_sphere_3d.field.e.label` `topic.geom_sphere_3d.field.f.label` `topic.geom_sphere_3d.field.g.label` `topic.geom_sphere_3d.field.cx.label` `topic.geom_sphere_3d.field.cy.label` `topic.geom_sphere_3d.field.cz.label` `topic.geom_sphere_3d.field.r.label` `topic.geom_sphere_3d.field.px1.label` `topic.geom_sphere_3d.field.py1.label` `topic.geom_sphere_3d.field.pz1.label` `topic.geom_sphere_3d.field.px2.label` `topic.geom_sphere_3d.field.py2.label` `topic.geom_sphere_3d.field.pz2.label` `topic.geom_sphere_3d.field.px3.label` `topic.geom_sphere_3d.field.py3.label` `topic.geom_sphere_3d.field.pz3.label` `topic.geom_sphere_3d.field.px4.label` `topic.geom_sphere_3d.field.py4.label` `topic.geom_sphere_3d.field.pz4.label` `topic.geom_sphere_3d.field.x0.label` `topic.geom_sphere_3d.field.y0.label` `topic.geom_sphere_3d.field.z0.label` `topic.geom_sphere_3d.field.nx.label` `topic.geom_sphere_3d.field.ny.label` `topic.geom_sphere_3d.field.nz.label` `topic.geom_sphere_3d.field.plane_d.label` `topic.geom_sphere_3d.field.cx2.label` `topic.geom_sphere_3d.field.cy2.label` `topic.geom_sphere_3d.field.cz2.label` `topic.geom_sphere_3d.field.r2.label` `topic.geom_sphere_3d.case.from_equation` `topic.geom_sphere_3d.case.through4` `topic.geom_sphere_3d.case.tangent_plane` `topic.geom_sphere_3d.case.plane_circle` `topic.geom_sphere_3d.case.sphere_circle` `ui.type.geom_sphere_3d` `topic.geom_coords_convert.title` `topic.geom_coords_convert.blurb` `topic.geom_coords_convert.field.system.label` `topic.geom_coords_convert.field.r.label` `topic.geom_coords_convert.field.theta.label` `topic.geom_coords_convert.field.z.label` `topic.geom_coords_convert.field.rho.label` `topic.geom_coords_convert.field.phi.label` `topic.geom_coords_convert.system.polar` `topic.geom_coords_convert.system.cylindrical` `topic.geom_coords_convert.system.spherical` `ui.type.geom_coords_convert` `step.title.geom_angle_bisector` `step.title.geom_centroid` `step.title.geom_circle_equation` `step.title.geom_circle_intersection` `step.title.geom_circumcenter` `step.title.geom_common_perpendicular` `step.title.geom_complete_square` `step.title.geom_convex_hull` `step.title.geom_coordinate_conversion` `step.title.geom_dihedral_angle` `step.title.geom_external_section` `step.title.geom_heron_area` `step.title.geom_homothety` `step.title.geom_incenter` `step.title.geom_jacobian` `step.title.geom_law_of_cosines` `step.title.geom_law_of_sines` `step.title.geom_line_plane_intersection` `step.title.geom_nine_point_center` `step.title.geom_orthocenter` `step.title.geom_perpendicular_bisector` `step.title.geom_plane_from_lines` `step.title.geom_plane_from_normal` `step.title.geom_plane_from_points` `step.title.geom_plane_plane_line` `step.title.geom_plane_sphere_circle` `step.title.geom_point_in_polygon` `step.title.geom_polar_line` `step.title.geom_polygon_centroid` `step.title.geom_polygon_perimeter` `step.title.geom_power_of_point` `step.title.geom_radical_axis` `step.title.geom_radical_center` `step.title.geom_section_formula` `step.title.geom_shoelace_area` `step.title.geom_skew_distance` `step.title.geom_solid_formulas` `step.title.geom_solid_lateral_area` `step.title.geom_solid_volume` `step.title.geom_sphere_sphere_circle` `step.title.geom_sphere_through_points` `step.title.geom_tangent_length` `step.title.geom_tangent_plane` `step.title.geom_triangle_given` `step.title.geom_triangle_radii` `step.title.geom_triangle_vertices` `step.title.geom_vector_products` `step.title.geom_vector_projection` `step.title.geom_vector_triple_product` `step.note.geom_angle_bisector` `step.note.geom_centroid` `step.note.geom_circle_equation` `step.note.geom_circle_intersection` `step.note.geom_circumcenter` `step.note.geom_common_perpendicular` `step.note.geom_complete_square` `step.note.geom_convex_hull` `step.note.geom_coordinate_conversion` `step.note.geom_dihedral_angle` `step.note.geom_external_section` `step.note.geom_heron_area` `step.note.geom_homothety` `step.note.geom_incenter` `step.note.geom_jacobian` `step.note.geom_law_of_cosines` `step.note.geom_law_of_sines` `step.note.geom_line_plane_intersection` `step.note.geom_nine_point_center` `step.note.geom_orthocenter` `step.note.geom_perpendicular_bisector` `step.note.geom_plane_from_lines` `step.note.geom_plane_from_normal` `step.note.geom_plane_from_points` `step.note.geom_plane_plane_line` `step.note.geom_plane_sphere_circle` `step.note.geom_point_in_polygon` `step.note.geom_polar_line` `step.note.geom_polygon_centroid` `step.note.geom_polygon_perimeter` `step.note.geom_power_of_point` `step.note.geom_radical_axis` `step.note.geom_radical_center` `step.note.geom_section_formula` `step.note.geom_shoelace_area` `step.note.geom_skew_distance` `step.note.geom_solid_formulas` `step.note.geom_solid_lateral_area` `step.note.geom_solid_volume` `step.note.geom_sphere_sphere_circle` `step.note.geom_sphere_through_points` `step.note.geom_tangent_length` `step.note.geom_tangent_plane` `step.note.geom_triangle_given` `step.note.geom_triangle_radii` `step.note.geom_triangle_vertices` `step.note.geom_vector_products` `step.note.geom_vector_projection` `step.note.geom_vector_triple_product` `check.geom_angle_bisector_on_side` `check.geom_angle_bisector_ratio` `check.geom_angle_range` `check.geom_angle_sum` `check.geom_area_positive` `check.geom_azimuth_round_trip` `check.geom_cartesian_identity` `check.geom_center_from_coefficients` `check.geom_centroid_average` `check.geom_centroid_inside_hull` `check.geom_circle_center_first_distance` `check.geom_circle_center_on_axis` `check.geom_circle_center_on_normal` `check.geom_circle_center_on_plane` `check.geom_circle_center_second_distance` `check.geom_circle_point_identity` `check.geom_circle_radius_relation` `check.geom_circumcenter_equidistant` `check.geom_circumradius_identity` `check.geom_common_perpendicular_orthogonal_first` `check.geom_common_perpendicular_orthogonal_second` `check.geom_coordinate_components_finite` `check.geom_cross_orthogonal_u` `check.geom_cross_orthogonal_v` `check.geom_direction_cosines_unit` `check.geom_euler_line` `check.geom_external_section_ratio` `check.geom_height_round_trip` `check.geom_heron_matches` `check.geom_homothety_maps_medial` `check.geom_hull_ccw` `check.geom_hull_contains_points` `check.geom_hull_perimeter_bound` `check.geom_incenter_barycentric` `check.geom_inradius_identity` `check.geom_internal_section_ratio` `check.geom_intersection_on_first_circle` `check.geom_intersection_on_first_plane` `check.geom_intersection_on_line` `check.geom_intersection_on_plane` `check.geom_intersection_on_radical_axis` `check.geom_intersection_on_second_circle` `check.geom_intersection_on_second_plane` `check.geom_jacobian_positive` `check.geom_lateral_not_above_surface` `check.geom_law_of_cosines_holds` `check.geom_line_orthogonal_normals` `check.geom_midpoint_identity` `check.geom_nine_point_center_midpoint` `check.geom_nine_point_radius` `check.geom_orthocenter_altitudes` `check.geom_perpendicular_bisector_equidistant` `check.geom_plane_contains_first_line` `check.geom_plane_contains_line_points` `check.geom_plane_contains_p1` `check.geom_plane_contains_p2` `check.geom_plane_contains_p3` `check.geom_plane_contains_point` `check.geom_plane_contains_second_line` `check.geom_plane_normal_nonzero` `check.geom_platonic_euler` `check.geom_point_location_matches_winding` `check.geom_polar_angle_round_trip` `check.geom_polar_distance_identity` `check.geom_polar_radius_round_trip` `check.geom_power_identity` `check.geom_prism_volume_identity` `check.geom_projection_orthogonal` `check.geom_projection_recomposition` `check.geom_pyramid_volume_identity` `check.geom_radial_round_trip` `check.geom_radical_axis_normal` `check.geom_radical_center_equal_power` `check.geom_radius_from_coefficients` `check.geom_shoelace_area_positive` `check.geom_skew_distance_matches_segment` `check.geom_sphere_contains_points` `check.geom_sphere_points_non_coplanar` `check.geom_sphere_volume_surface_relation` `check.geom_surface_positive` `check.geom_tangent_length_identity` `check.geom_tangent_normal_radial` `check.geom_tangent_plane_contains_point` `check.geom_tangent_point_on_sphere` `check.geom_torus_volume_surface_relation` `check.geom_triangle_inequality_holds` `check.geom_triple_product_determinant` `check.geom_vector_triple_identity` `check.geom_volume_positive` `error.geom_ambiguous_ssa` `error.geom_circles_do_not_intersect` `error.geom_coincident_circles` `error.geom_collinear_points` `error.geom_concentric_circles` `error.geom_concentric_spheres` `error.geom_coplanar_points` `error.geom_degenerate_plane` `error.geom_degenerate_polygon` `error.geom_degenerate_sphere` `error.geom_degenerate_triangle` `error.geom_invalid_angle` `error.geom_invalid_dimensions` `error.geom_invalid_triangle` `error.geom_line_parallel_plane` `error.geom_missing_vertex` `error.geom_no_radical_center` `error.geom_no_solution_ssa` `error.geom_nonpositive_length` `error.geom_parallel_planes` `error.geom_plane_misses_sphere` `error.geom_point_not_on_sphere` `error.geom_polygon_too_few_sides` `error.geom_polygon_too_many_sides` `error.geom_skew_lines` `error.geom_spheres_do_not_intersect` `error.geom_unknown_case` `error.geom_unknown_coordinate_system` `error.geom_unknown_mode` `error.geom_unknown_solid` `error.geom_zero_vector`
`topic.geom_curve_2d_diff.title`
`topic.geom_curve_2d_diff.blurb`
`topic.geom_curve_2d_diff.field.form.label`
`topic.geom_curve_2d_diff.form.parametric`
`topic.geom_curve_2d_diff.form.explicit`
`topic.geom_curve_2d_diff.form.polar`
`topic.geom_curve_2d_diff.field.x.label`
`topic.geom_curve_2d_diff.field.y.label`
`topic.geom_curve_2d_diff.field.r.label`
`topic.geom_curve_2d_diff.field.var.label`
`topic.geom_curve_2d_diff.field.at.label`
`topic.geom_osculating_evolute.title`
`topic.geom_osculating_evolute.blurb`
`topic.geom_osculating_evolute.field.form.label`
`topic.geom_osculating_evolute.form.parametric`
`topic.geom_osculating_evolute.form.explicit`
`topic.geom_osculating_evolute.form.polar`
`topic.geom_osculating_evolute.field.x.label`
`topic.geom_osculating_evolute.field.y.label`
`topic.geom_osculating_evolute.field.r.label`
`topic.geom_osculating_evolute.field.var.label`
`topic.geom_osculating_evolute.field.at.label`
`topic.geom_frenet_3d.title`
`topic.geom_frenet_3d.blurb`
`topic.geom_frenet_3d.field.x.label`
`topic.geom_frenet_3d.field.y.label`
`topic.geom_frenet_3d.field.z.label`
`topic.geom_frenet_3d.field.var.label`
`topic.geom_frenet_3d.field.at.label`
`topic.geom_arc_reparam.title`
`topic.geom_arc_reparam.blurb`
`topic.geom_arc_reparam.field.x.label`
`topic.geom_arc_reparam.field.y.label`
`topic.geom_arc_reparam.field.z.label`
`topic.geom_arc_reparam.field.var.label`
`topic.geom_arc_reparam.field.t0.label`
`topic.geom_arc_reparam.field.t1.label`
`topic.geom_isoclines.title`
`topic.geom_isoclines.blurb`
`topic.geom_isoclines.field.p.label`
`topic.geom_isoclines.field.q.label`
`topic.geom_isoclines.field.f.label`
`topic.geom_isoclines.field.m.label`
`topic.geom_phase_geometry.title`
`topic.geom_phase_geometry.blurb`
`topic.geom_phase_geometry.field.a.label`
`topic.geom_phase_geometry.field.b.label`
`topic.geom_phase_geometry.field.c.label`
`topic.geom_phase_geometry.field.d.label`
`ui.type.geom_curve_2d_diff`
`ui.type.geom_osculating_evolute`
`ui.type.geom_frenet_3d`
`ui.type.geom_arc_reparam`
`ui.type.geom_isoclines`
`ui.type.geom_phase_geometry`
`ui.geometry.curvature_profile`
`step.title.geom_curve_derivatives`
`step.note.geom_curve_derivatives`
`step.title.geom_curve_speed`
`step.note.geom_curve_speed`
`step.title.geom_curve_frame`
`step.note.geom_curve_frame`
`step.title.geom_curve_curvature`
`step.note.geom_curve_curvature`
`step.title.geom_osculating_circle`
`step.note.geom_osculating_circle`
`step.title.geom_evolute`
`step.note.geom_evolute`
`step.title.geom_involute`
`step.note.geom_involute`
`step.title.geom_frenet_frame`
`step.note.geom_frenet_frame`
`step.title.geom_frenet_curvature`
`step.note.geom_frenet_curvature`
`step.title.geom_frenet_planes`
`step.note.geom_frenet_planes`
`step.title.geom_arc_length`
`step.note.geom_arc_length`
`step.title.geom_arc_inversion`
`step.note.geom_arc_inversion`
`step.title.geom_isocline_family`
`step.note.geom_isocline_family`
`step.title.geom_phase_matrix`
`step.note.geom_phase_matrix`
`step.title.geom_phase_eigen`
`step.note.geom_phase_eigen`
`step.title.geom_phase_subspaces`
`step.note.geom_phase_subspaces`
`check.geom_curve_regular`
`check.geom_tangent_unit`
`check.geom_normal_unit`
`check.geom_tangent_normal_orthogonal`
`check.geom_frenet_equation_2d`
`check.geom_osculating_center_on_normal`
`check.geom_osculating_radius`
`check.geom_frenet_unit_tangent`
`check.geom_frenet_unit_normal`
`check.geom_frenet_unit_binormal`
`check.geom_frenet_orthogonality`
`check.geom_frenet_equation`
`check.geom_arc_speed_derivative`
`check.geom_arc_numeric_matches`
`check.geom_arc_numeric_positive`
`check.geom_isocline_equation`
`check.geom_isocline_slope`
`check.geom_phase_trace`
`check.geom_phase_determinant`
`check.geom_phase_eigenvector_1`
`check.geom_phase_eigenvector_2`
`warning.geom_zero_curvature`
`warning.geom_straight_line_frame_undefined`
`warning.geom_arc_length_not_elementary`
`warning.geom_arc_inversion_numeric`
`error.geom_unknown_curve_form`
`error.geom_bad_parameter`
`error.geom_non_regular_curve`
`error.geom_zero_curvature`
`error.geom_bad_expression`
`error.geom_degenerate_field`
`check.geom_phase_equilibrium`
`check.geom_phase_jacobian`
`error.geom_not_equilibrium`
`step.note.geom_phase_jacobian`
`step.note.geom_phase_nonlinear`
`step.title.geom_phase_jacobian`
`step.title.geom_phase_nonlinear`
`topic.geom_phase_geometry.field.f.label`
`topic.geom_phase_geometry.field.g.label`
`topic.geom_phase_geometry.field.x0.label`
`topic.geom_phase_geometry.field.y0.label`
`check.geom_conic_center`
`check.geom_conic_classification`
`check.geom_conic_determinant`
`check.geom_conic_trace`
`check.geom_fit_normal_equations`
`check.geom_fit_orthogonal_residual`
`check.geom_fit_sse`
`check.geom_quadratic_form_signature`
`check.geom_quadratic_form_trace`
`check.geom_quadric_class`
`check.geom_quadric_determinant`
`check.geom_quadric_signature`
`check.geom_quadric_trace`
`check.geom_transform3_columns`
`check.geom_transform3_inverse`
`check.geom_transform3_orthogonal`
`check.geom_transform3_point`
`check.geom_transform3_quaternion`
`check.geom_transform_columns`
`check.geom_transform_determinant`
`check.geom_transform_fixed`
`check.geom_transform_inverse`
`check.geom_transform_point`
`error.geom_bad_axis`
`error.geom_bad_data`
`error.geom_bad_degree`
`error.geom_bad_dimension`
`error.geom_bad_matrix`
`error.geom_bad_quaternion`
`error.geom_nonrational_coefficient`
`error.geom_not_symmetric`
`error.geom_singular_normal_equations`
`error.geom_underdetermined`
`error.geom_unknown_euler_order`
`error.geom_unknown_transform`
`step.note.geom_conic_canonical`
`step.note.geom_conic_invariants`
`step.note.geom_conic_rotation`
`step.note.geom_fit_normal_equations`
`step.note.geom_fit_polynomial`
`step.note.geom_quadratic_form_matrix`
`step.note.geom_quadratic_form_signature`
`step.note.geom_quadric_invariants`
`step.note.geom_quadric_signs`
`step.note.geom_transform3_image`
`step.note.geom_transform3_matrix`
`step.note.geom_transform_image`
`step.note.geom_transform_matrix`
`step.title.geom_conic_canonical`
`step.title.geom_conic_invariants`
`step.title.geom_conic_rotation`
`step.title.geom_fit_normal_equations`
`step.title.geom_fit_polynomial`
`step.title.geom_quadratic_form_matrix`
`step.title.geom_quadratic_form_signature`
`step.title.geom_quadric_invariants`
`step.title.geom_quadric_signs`
`step.title.geom_transform3_image`
`step.title.geom_transform3_matrix`
`step.title.geom_transform_image`
`step.title.geom_transform_matrix`
`topic.geom_conic_classify.blurb`
`topic.geom_conic_classify.field.a.label`
`topic.geom_conic_classify.field.b.label`
`topic.geom_conic_classify.field.c.label`
`topic.geom_conic_classify.field.d.label`
`topic.geom_conic_classify.field.e.label`
`topic.geom_conic_classify.field.f.label`
`topic.geom_conic_classify.title`
`topic.geom_least_squares_fit.blurb`
`topic.geom_least_squares_fit.field.degree.label`
`topic.geom_least_squares_fit.field.xs.label`
`topic.geom_least_squares_fit.field.ys.label`
`topic.geom_least_squares_fit.title`
`topic.geom_quadratic_form.blurb`
`topic.geom_quadratic_form.field.m.label`
`topic.geom_quadratic_form.field.n.label`
`topic.geom_quadratic_form.title`
`topic.geom_quadric_classify.blurb`
`topic.geom_quadric_classify.field.a.label`
`topic.geom_quadric_classify.field.b.label`
`topic.geom_quadric_classify.field.c.label`
`topic.geom_quadric_classify.field.d.label`
`topic.geom_quadric_classify.field.e.label`
`topic.geom_quadric_classify.field.f.label`
`topic.geom_quadric_classify.field.g.label`
`topic.geom_quadric_classify.field.h.label`
`topic.geom_quadric_classify.field.i.label`
`topic.geom_quadric_classify.field.j.label`
`topic.geom_quadric_classify.title`
`topic.geom_transform_2d.blurb`
`topic.geom_transform_2d.field.a.label`
`topic.geom_transform_2d.field.angle.label`
`topic.geom_transform_2d.field.axis.label`
`topic.geom_transform_2d.field.b.label`
`topic.geom_transform_2d.field.c.label`
`topic.geom_transform_2d.field.d.label`
`topic.geom_transform_2d.field.kind.label`
`topic.geom_transform_2d.field.kx.label`
`topic.geom_transform_2d.field.ky.label`
`topic.geom_transform_2d.field.px.label`
`topic.geom_transform_2d.field.py.label`
`topic.geom_transform_2d.field.sx.label`
`topic.geom_transform_2d.field.sy.label`
`topic.geom_transform_2d.field.tx.label`
`topic.geom_transform_2d.field.ty.label`
`topic.geom_transform_2d.kind.matrix`
`topic.geom_transform_2d.kind.reflect`
`topic.geom_transform_2d.kind.rotate`
`topic.geom_transform_2d.kind.scale`
`topic.geom_transform_2d.kind.shear`
`topic.geom_transform_2d.kind.translate`
`topic.geom_transform_2d.title`
`topic.geom_transform_3d.blurb`
`topic.geom_transform_3d.field.angle.label`
`topic.geom_transform_3d.field.axis.label`
`topic.geom_transform_3d.field.kind.label`
`topic.geom_transform_3d.field.m.label`
`topic.geom_transform_3d.field.order.label`
`topic.geom_transform_3d.field.pitch.label`
`topic.geom_transform_3d.field.px.label`
`topic.geom_transform_3d.field.py.label`
`topic.geom_transform_3d.field.pz.label`
`topic.geom_transform_3d.field.qw.label`
`topic.geom_transform_3d.field.qx.label`
`topic.geom_transform_3d.field.qy.label`
`topic.geom_transform_3d.field.qz.label`
`topic.geom_transform_3d.field.roll.label`
`topic.geom_transform_3d.field.sx.label`
`topic.geom_transform_3d.field.sy.label`
`topic.geom_transform_3d.field.sz.label`
`topic.geom_transform_3d.field.tx.label`
`topic.geom_transform_3d.field.ty.label`
`topic.geom_transform_3d.field.tz.label`
`topic.geom_transform_3d.field.yaw.label`
`topic.geom_transform_3d.kind.axis_angle`
`topic.geom_transform_3d.kind.euler`
`topic.geom_transform_3d.kind.matrix`
`topic.geom_transform_3d.kind.quaternion`
`topic.geom_transform_3d.kind.reflect`
`topic.geom_transform_3d.kind.scale`
`topic.geom_transform_3d.kind.translate`
`topic.geom_transform_3d.title`
`ui.type.geom_conic_classify`
`ui.type.geom_least_squares_fit`
`ui.type.geom_quadratic_form`
`ui.type.geom_quadric_classify`
`ui.type.geom_transform_2d`
`ui.type.geom_transform_3d`
`warning.geom_quadratic_form_numeric_eigenvalues`
`warning.geom_quadric_numeric_eigenvalues`
`warning.geom_singular_transform`
`warning.geom_transform_numeric_quaternion`
`check.geom_christoffel_metric`
`check.geom_christoffel_symmetry`
`check.geom_geodesic_equations`
`check.geom_geodesic_initial`
`check.geom_geodesic_numeric`
`check.geom_geodesic_speed`
`check.geom_surface_asymptotic`
`check.geom_surface_direction`
`check.geom_surface_first_determinant`
`check.geom_surface_first_positive`
`check.geom_surface_gauss`
`check.geom_surface_gram`
`check.geom_surface_mean`
`check.geom_surface_mixed_partial`
`check.geom_surface_normal_curvature`
`check.geom_surface_plane`
`check.geom_surface_regular`
`check.geom_surface_second_normal`
`check.geom_surface_tangent_normal`
`check.geom_surface_unit_normal`
`error.geom_degenerate_direction`
`error.geom_singular_surface`
`error.geom_unknown_surface_form`
`step.note.geom_christoffel_metric`
`step.note.geom_christoffel_symbols`
`step.note.geom_geodesic_equations`
`step.note.geom_geodesic_path`
`step.note.geom_surface_derivatives`
`step.note.geom_surface_parametrization`
`step.title.geom_christoffel_metric`
`step.title.geom_christoffel_symbols`
`step.title.geom_geodesic_equations`
`step.title.geom_geodesic_path`
`step.title.geom_surface_derivatives`
`step.title.geom_surface_parametrization`
`topic.geom_christoffel.blurb`
`topic.geom_christoffel.field.f.label`
`topic.geom_christoffel.field.form.label`
`topic.geom_christoffel.field.u0.label`
`topic.geom_christoffel.field.v0.label`
`topic.geom_christoffel.field.x.label`
`topic.geom_christoffel.field.y.label`
`topic.geom_christoffel.field.z.label`
`topic.geom_christoffel.form.graph`
`topic.geom_christoffel.form.parametric`
`topic.geom_christoffel.title`
`topic.geom_first_fundamental.blurb`
`topic.geom_first_fundamental.field.f.label`
`topic.geom_first_fundamental.field.form.label`
`topic.geom_first_fundamental.field.u0.label`
`topic.geom_first_fundamental.field.v0.label`
`topic.geom_first_fundamental.field.x.label`
`topic.geom_first_fundamental.field.y.label`
`topic.geom_first_fundamental.field.z.label`
`topic.geom_first_fundamental.form.graph`
`topic.geom_first_fundamental.form.parametric`
`topic.geom_first_fundamental.title`
`topic.geom_geodesics.blurb`
`topic.geom_geodesics.field.f.label`
`topic.geom_geodesics.field.form.label`
`topic.geom_geodesics.field.speed.label`
`topic.geom_geodesics.field.steps.label`
`topic.geom_geodesics.field.theta.label`
`topic.geom_geodesics.field.tmax.label`
`topic.geom_geodesics.field.u0.label`
`topic.geom_geodesics.field.v0.label`
`topic.geom_geodesics.field.x.label`
`topic.geom_geodesics.field.y.label`
`topic.geom_geodesics.field.z.label`
`topic.geom_geodesics.form.graph`
`topic.geom_geodesics.form.parametric`
`topic.geom_geodesics.title`
`topic.geom_second_fundamental.blurb`
`topic.geom_second_fundamental.field.f.label`
`topic.geom_second_fundamental.field.form.label`
`topic.geom_second_fundamental.field.u0.label`
`topic.geom_second_fundamental.field.v0.label`
`topic.geom_second_fundamental.field.x.label`
`topic.geom_second_fundamental.field.y.label`
`topic.geom_second_fundamental.field.z.label`
`topic.geom_second_fundamental.form.graph`
`topic.geom_second_fundamental.form.parametric`
`topic.geom_second_fundamental.title`
`topic.geom_surface_curvature.blurb`
`topic.geom_surface_curvature.field.f.label`
`topic.geom_surface_curvature.field.form.label`
`topic.geom_surface_curvature.field.u0.label`
`topic.geom_surface_curvature.field.v0.label`
`topic.geom_surface_curvature.field.x.label`
`topic.geom_surface_curvature.field.y.label`
`topic.geom_surface_curvature.field.z.label`
`topic.geom_surface_curvature.form.graph`
`topic.geom_surface_curvature.form.parametric`
`topic.geom_surface_curvature.title`
`topic.geom_surface_curves.blurb`
`topic.geom_surface_curves.field.f.label`
`topic.geom_surface_curves.field.form.label`
`topic.geom_surface_curves.field.theta.label`
`topic.geom_surface_curves.field.u0.label`
`topic.geom_surface_curves.field.v0.label`
`topic.geom_surface_curves.field.x.label`
`topic.geom_surface_curves.field.y.label`
`topic.geom_surface_curves.field.z.label`
`topic.geom_surface_curves.form.graph`
`topic.geom_surface_curves.form.parametric`
`topic.geom_surface_curves.title`
`topic.geom_surface_tangent.blurb`
`topic.geom_surface_tangent.field.f.label`
`topic.geom_surface_tangent.field.form.label`
`topic.geom_surface_tangent.field.u0.label`
`topic.geom_surface_tangent.field.v0.label`
`topic.geom_surface_tangent.field.x.label`
`topic.geom_surface_tangent.field.y.label`
`topic.geom_surface_tangent.field.z.label`
`topic.geom_surface_tangent.form.graph`
`topic.geom_surface_tangent.form.parametric`
`topic.geom_surface_tangent.title`
`ui.type.geom_christoffel`
`ui.type.geom_first_fundamental`
`ui.type.geom_geodesics`
`ui.type.geom_second_fundamental`
`ui.type.geom_surface_curvature`
`ui.type.geom_surface_curves`
`ui.type.geom_surface_tangent`
`warning.geom_geodesic_numeric_failure`
`warning.geom_geodesic_path_numeric`
`warning.geom_surface_numeric_curvature`
`check.geom_barycentric_areas`
`check.geom_barycentric_reconstruct`
`check.geom_barycentric_sum`
`check.geom_bezier_derivative`
`check.geom_bezier_endpoints`
`check.geom_bezier_length`
`check.geom_bezier_partition`
`check.geom_bezier_subdivision`
`check.geom_delaunay_coverage`
`check.geom_delaunay_euler`
`check.geom_delaunay_incircle`
`check.geom_delaunay_orientation`
`check.geom_projective_cross_ratio`
`check.geom_projective_incidence`
`check.geom_projective_inverse`
`check.geom_projective_line`
`check.geom_resultant_antisymmetry`
`check.geom_resultant_gcd`
`check.geom_resultant_product`
`check.geom_resultant_zero`
`check.geom_voronoi_equidistant`
`error.geom_bad_polynomial`
`step.note.geom_barycentric_areas`
`step.note.geom_barycentric_solve`
`step.note.geom_bezier_bernstein`
`step.note.geom_bezier_subdivision`
`step.note.geom_delaunay_triangulation`
`step.note.geom_projective_cross_ratio`
`step.note.geom_projective_homography`
`step.note.geom_resultant_elimination`
`step.note.geom_resultant_sylvester`
`step.note.geom_voronoi_dual`
`step.title.geom_barycentric_areas`
`step.title.geom_barycentric_solve`
`step.title.geom_bezier_bernstein`
`step.title.geom_bezier_subdivision`
`step.title.geom_delaunay_triangulation`
`step.title.geom_projective_cross_ratio`
`step.title.geom_projective_homography`
`step.title.geom_resultant_elimination`
`step.title.geom_resultant_sylvester`
`step.title.geom_voronoi_dual`
`topic.geom_barycentric.blurb`
`topic.geom_barycentric.case.point`
`topic.geom_barycentric.case.weights`
`topic.geom_barycentric.field.a.label`
`topic.geom_barycentric.field.b.label`
`topic.geom_barycentric.field.c.label`
`topic.geom_barycentric.field.case.label`
`topic.geom_barycentric.field.p.label`
`topic.geom_barycentric.field.weights.label`
`topic.geom_barycentric.title`
`topic.geom_bezier_spline.blurb`
`topic.geom_bezier_spline.field.points.label`
`topic.geom_bezier_spline.field.t.label`
`topic.geom_bezier_spline.title`
`topic.geom_projective_2d.blurb`
`topic.geom_projective_2d.field.h.label`
`topic.geom_projective_2d.field.line.label`
`topic.geom_projective_2d.field.p.label`
`topic.geom_projective_2d.field.points.label`
`topic.geom_projective_2d.title`
`topic.geom_resultant_elim.blurb`
`topic.geom_resultant_elim.field.p.label`
`topic.geom_resultant_elim.field.q.label`
`topic.geom_resultant_elim.field.var.label`
`topic.geom_resultant_elim.title`
`topic.geom_voronoi_delaunay.blurb`
`topic.geom_voronoi_delaunay.field.points.label`
`topic.geom_voronoi_delaunay.title`
`ui.type.geom_barycentric`
`ui.type.geom_bezier_spline`
`ui.type.geom_projective_2d`
`ui.type.geom_resultant_elim`
`ui.type.geom_voronoi_delaunay`
`warning.geom_bezier_length_unavailable`
`warning.geom_bezier_numeric_length`
`warning.geom_point_at_infinity`
`warning.geom_weights_normalized`
`plot.empty_mesh`


































































 `ui.balanced` `ui.draw_surface` `ui.fast`
`ui.fine` `ui.implicit_mesh_capped` `ui.implicit_surface`
`ui.implicit_surface_subtitle` `ui.implicit_triangles` `ui.resolution`
`ui.ultra`
`plot.empty_curve` `ui.curve_3d` `ui.curve_3d_subtitle` `ui.curve_points`
`ui.curve_x` `ui.curve_y` `ui.curve_z` `ui.draw_curve` `ui.param_surface_3d`
`ui.param_surface_3d_subtitle` `ui.param_triangles` `ui.surface_x`
`ui.surface_y` `ui.surface_z`
`ui.the_native_engine_is_not_loaded_so_the_curve_c`

`check.geom_conic_eccentricity` `check.geom_conic_asymptote`
`warning.geom_conic_numeric_elements` `check.geom_metric_positive_definite`
`check.geom_surface_principal_direction` `check.geom_theorema_egregium`
`check.geom_geodesic_constant_speed`
`check.geom_jacobian_determinant`
`step.title.geom_fit_circle` `step.note.geom_fit_circle` `step.title.geom_fit_tls`
`step.note.geom_fit_tls` `step.title.geom_fit_plane` `step.note.geom_fit_plane`
`check.geom_fit_circle_center` `check.geom_fit_tls_eigen` `check.geom_fit_tls_centroid`
`check.geom_fit_line_residual` `error.geom_unknown_fit_kind`
`check.geom_transform3_svd` `warning.geom_transform_numeric_svd`
`check.geom_quadratic_form_cholesky` `check.geom_quadratic_form_ellipsoid`
`step.title.geom_implicit_surface` `step.note.geom_implicit_surface`
`check.geom_surface_on_level` `error.geom_point_not_on_surface`
`ui.curvature` `ui.curvature_none` `ui.gaussian_curvature` `ui.mean_curvature`
`topic.geom_projective_2d.field.givens.label` `topic.geom_projective_2d.givens.matrix` `topic.geom_projective_2d.givens.correspondences` `topic.geom_projective_2d.field.src.label` `topic.geom_projective_2d.field.dst.label`
`check.geom_projective_correspondence` `error.geom_degenerate_correspondence`
`check.geom_bezier_curvature` `warning.geom_bezier_curvature_undefined`
`ui.reset_view`
`ui.solid_preview`
`topic.geom_barycentric.case.trilinear` `topic.geom_barycentric.field.tri.label` `check.geom_trilinear_relation` `check.geom_trilinear_normalized`
`topic.geom_projective_2d.field.case.label` `topic.geom_projective_2d.case.homography` `topic.geom_projective_2d.case.duality` `topic.geom_projective_2d.field.conic.label` `step.title.geom_projective_duality` `step.note.geom_projective_duality` `check.geom_duality_incidence` `check.geom_duality_adjugate` `check.geom_duality_pole`
`topic.geom_resultant_elim.field.case.label` `topic.geom_resultant_elim.case.resultant` `topic.geom_resultant_elim.case.implicitize` `topic.geom_resultant_elim.field.param.label` `topic.geom_resultant_elim.field.x_expr.label` `topic.geom_resultant_elim.field.y_expr.label` `step.title.geom_implicitize` `step.note.geom_implicitize` `check.geom_implicitize_vanishing` `warning.geom_implicitize_degenerate`

`topic.geom_global_surface.title` `topic.geom_global_surface.blurb` `ui.type.geom_global_surface` `topic.geom_global_surface.field.case.label` `topic.geom_global_surface.case.gauss_bonnet` `topic.geom_global_surface.case.parallel_transport` `topic.geom_global_surface.case.minimal_surface` `topic.geom_global_surface.field.form.label` `topic.geom_global_surface.field.x.label` `topic.geom_global_surface.field.y.label` `topic.geom_global_surface.field.z.label` `topic.geom_global_surface.field.f.label` `topic.geom_global_surface.field.u1.label` `topic.geom_global_surface.field.u2.label` `topic.geom_global_surface.field.v1.label` `topic.geom_global_surface.field.v2.label` `topic.geom_global_surface.field.chi.label` `topic.geom_global_surface.field.samples.label` `topic.geom_global_surface.field.curve_u.label` `topic.geom_global_surface.field.curve_v.label` `topic.geom_global_surface.field.t0.label` `topic.geom_global_surface.field.t1.label` `topic.geom_global_surface.field.vector_u.label` `topic.geom_global_surface.field.vector_v.label` `topic.geom_global_surface.field.steps.label` `topic.geom_global_surface.form.parametric` `topic.geom_global_surface.form.graph` `step.title.geom_gauss_bonnet` `step.note.geom_gauss_bonnet` `step.title.geom_gauss_bonnet_integral` `step.note.geom_gauss_bonnet_integral` `step.title.geom_parallel_transport` `step.note.geom_parallel_transport` `step.title.geom_parallel_transport_path` `step.note.geom_parallel_transport_path` `step.title.geom_minimal_surface` `step.note.geom_minimal_surface` `step.title.geom_minimal_equation` `step.note.geom_minimal_equation` `check.geom_gauss_bonnet` `check.geom_transport_norm` `check.geom_transport_holonomy` `check.geom_minimal_classification` `check.geom_minimal_definition` `check.geom_minimal_equation` `warning.geom_gauss_bonnet_numeric` `warning.geom_transport_numeric` `warning.geom_minimal_numeric` `error.geom_gauss_bonnet_numeric_failure` `error.geom_transport_numeric_failure` `error.geom_minimal_numeric_failure` `error.geom_curve_parameter`

`topic.geom_polygon_clip.title` `topic.geom_polygon_clip.blurb` `topic.geom_polygon_clip.field.subject.label` `topic.geom_polygon_clip.field.window.label` `ui.type.geom_polygon_clip` `step.title.geom_clip_window` `step.note.geom_clip_window` `step.title.geom_clip_halfplanes` `step.note.geom_clip_halfplanes` `step.title.geom_clip_result` `step.note.geom_clip_result` `check.geom_clip_inside_window` `check.geom_clip_area_bounds` `check.geom_clip_subject_contains` `warning.geom_clip_degenerate`

`topic.geom_convex_hull.title` `topic.geom_convex_hull.blurb` `topic.geom_convex_hull.field.points.label` `ui.type.geom_convex_hull` `step.title.geom_hull_sort` `step.note.geom_hull_sort` `step.title.geom_hull_chain` `step.note.geom_hull_chain` `step.title.geom_hull_result` `step.note.geom_hull_result` `check.geom_hull_contains_input` `check.geom_hull_convex` `check.geom_hull_vertices_from_input` `check.geom_hull_area_bound` `warning.geom_hull_duplicates` `warning.geom_hull_collinear` `warning.geom_hull_degenerate` `topic.geom_mesh_simplify.title` `topic.geom_mesh_simplify.blurb` `topic.geom_mesh_simplify.field.vertices.label` `topic.geom_mesh_simplify.field.faces.label` `topic.geom_mesh_simplify.field.target.label` `ui.type.geom_mesh_simplify` `step.title.geom_mesh_validate` `step.note.geom_mesh_validate` `step.title.geom_mesh_quadrics` `step.note.geom_mesh_quadrics` `step.title.geom_mesh_collapse` `step.note.geom_mesh_collapse` `step.title.geom_mesh_result` `step.note.geom_mesh_result` `check.geom_mesh_closed` `check.geom_mesh_consistent` `check.geom_mesh_no_degenerate_faces` `check.geom_mesh_volume_sign` `check.geom_mesh_bounds` `check.geom_mesh_reduced` `check.geom_mesh_target` `warning.geom_mesh_numeric` `warning.geom_mesh_target_unreached` `warning.geom_mesh_unchanged`
`error.geom_nonconvex_window` `error.geom_self_intersecting_polygon` `error.invalid_number` `error.missing_argument` `check.discrete_relation_closure_contains_input` `check.discrete_relation_closure_transitive` `check.discrete_relation_flags_match` `step.note.discrete_relation_closure` `step.note.discrete_relation_matrix` `step.note.discrete_relation_order` `step.note.discrete_relation_properties` `step.title.discrete_relation_closure` `step.title.discrete_relation_matrix` `step.title.discrete_relation_order` `step.title.discrete_relation_properties` `check.discrete_crt_modulus` `check.discrete_crt_solution` `error.inconsistent_congruences` `step.note.discrete_crt_merge` `step.title.discrete_crt_merge` `check.discrete_boolean_equivalent` `check.discrete_boolean_minimal_pos` `check.discrete_boolean_minimal_sop` `step.title.discrete_boolean_forms` `step.note.discrete_boolean_forms` `step.title.discrete_boolean_minimal` `step.note.discrete_boolean_minimal` `step.title.discrete_boolean_kmap` `step.note.discrete_boolean_kmap` `step.title.discrete_boolean_equivalence` `step.note.discrete_boolean_equivalence` `check.describe_fences` `check.describe_z_scores` `check.describe_histogram_total` `step.title.describe_five_number` `step.note.describe_five_number` `step.title.describe_moments` `step.note.describe_moments` `step.title.describe_histogram` `step.note.describe_histogram` `topic.field.bin_rule` `topic.choice.quantile_inverted_cdf` `topic.choice.quantile_averaged_inverted_cdf` `topic.choice.quantile_closest_observation` `topic.choice.quantile_interpolated_inverted_cdf` `topic.choice.quantile_hazen` `topic.choice.quantile_weibull` `topic.choice.quantile_linear` `topic.choice.quantile_median_unbiased` `topic.choice.quantile_normal_unbiased` `topic.choice.bin_sturges` `topic.choice.bin_scott` `topic.choice.bin_fd` `check.geom_ssa_two_solutions` `step.title.geom_ssa_candidates` `step.note.geom_ssa_candidates` `step.title.choose_the_interval` `step.note.ci_choose_t` `step.note.ci_choose_z` `step.note.ci_choose_proportion` `step.note.ci_choose_variance` `step.note.ci_choose_difference` `check.ci_contains_estimate` `check.ci_probability_bounds` `topic.field.parameter` `topic.choice.parameter_mean` `topic.choice.parameter_proportion` `topic.choice.parameter_variance` `topic.choice.parameter_difference` `topic.choice.method_wald` `topic.choice.method_wilson` `topic.choice.method_clopper_pearson` `topic.choice.survival` `topic.choice.mean` `topic.choice.variance` `topic.field.alternative` `topic.field.alpha` `topic.choice.side_two_sided` `topic.choice.side_less` `topic.choice.side_greater` `topic.choice.method_welch` `topic.choice.method_pooled` `topic.choice.method_paired` `check.p_value_matches_decision` `check.effect_size_sign_matches_statistic` `step.title.chisq_expected_table` `step.note.chisq_expected_table` `warning.prob_low_expected_count` `check.chisq_contributions_sum` `step.title.anova_table` `step.note.anova_assumptions` `check.anova_ss_decomposition` `check.anova_f_ratio` `topic.field.x0` `step.title.regression_normal_equations` `step.note.regression_normal_equations` `check.regression_residuals_sum_zero` `check.regression_normal_equations` `check.regression_adj_r2_bounds` `topic.field.steps` `topic.field.initial` `check.markov_power_stochastic` `check.markov_initial_stochastic` `check.markov_absorption_rows_sum_one` `check.markov_period_positive` `step.title.power_analysis` `step.note.power_normal_approximation` `check.power_is_probability` `topic.choice.mgf` `topic.choice.interval` `topic.field.t` `error.prob.mgf_does_not_exist` `error.prob.mgf_diverges` `error.prob.moment_undefined` `topic.field.lower` `topic.field.upper` `topic.choice.normal_approx` `topic.choice.with_correction` `topic.choice.without_correction` `topic.choice.lower_tail` `topic.choice.upper_tail` `topic.field.evidence` `step.title.update_with_the_evidence` `step.note.sequential_update` `step.title.multiply_the_branch_probabilities` `check.sequential_update_matches_joint` `topic.choice.bfs` `topic.choice.dfs` `step.title.run_the_traversal` `check.traversal_covers_reachable_vertices` `topic.choice.bellman_ford` `topic.choice.floyd` `step.title.relax_the_edges` `step.title.compare_every_pair` `check.no_negative_cycle` `topic.choice.no_posthoc` `topic.choice.tukey` `topic.field.posthoc` `step.title.tukey_hsd` `step.note.tukey_hsd` `check.tukey_critical_value` `check.tukey_p_values` `check.tukey_intervals` `plot.rejection_region` `plot.observed_statistic` `topic.choice.first_kind_unsigned` `check.discrete_stirling_recurrence` `check.discrete_stirling_factorial` `step.title.discrete_crt_euclid` `step.note.discrete_crt_euclid` `check.discrete_crt_inverse` `topic.choice.partition_none` `topic.choice.partition_distinct` `topic.choice.partition_odd` `topic.choice.partition_atmost` `topic.field.restriction` `step.note.discrete_partitions_generating` `check.discrete_partition_count` `check.discrete_partition_restriction` `check.discrete_partition_ferrers` `step.title.geom_surface_lines_of_curvature` `step.note.geom_surface_lines_of_curvature` `step.title.geom_surface_dupin` `step.note.geom_surface_dupin` `step.title.geom_surface_meusnier` `step.note.geom_surface_meusnier` `step.title.geom_surface_euler` `step.note.geom_surface_euler` `check.geom_surface_lines_of_curvature` `check.geom_surface_euler` `check.geom_geodesic_closed_form` `check.geom_geodesic_step_error` `step.title.discrete_isprime_method` `step.note.discrete_isprime_method` `step.title.discrete_isprime_witness` `step.note.discrete_isprime_witness` `check.discrete_isprime_witness` `step.title.discrete_factorize_method` `step.note.discrete_factorize_method` `check.discrete_factorize_product` `check.discrete_factorize_prime_factors` `step.title.discrete_prim` `step.note.discrete_prim` `check.discrete_mst_tree` `check.discrete_mst_cut` `check.discrete_mst_matches_kruskal` `step.title.discrete_mincut` `step.note.discrete_mincut` `check.discrete_maxflow_conservation` `check.discrete_maxflow_mincut` `check.prob_regression_exact` `step.title.recurrence_forcing_ansatz` `step.note.recurrence_forcing_ansatz` `check.recurrence_forcing` `warning.recurrence_no_closed_form` `step.title.geom_bspline_definition` `step.note.geom_bspline_definition` `step.title.geom_bspline_knot_insertion` `step.note.geom_bspline_knot_insertion` `step.title.geom_bspline_elevation` `step.note.geom_bspline_elevation` `check.geom_bspline_partition` `check.geom_bspline_basis` `check.geom_bspline_insertion` `check.geom_bspline_elevation` `topic.field.degree` `topic.field.knots` `topic.field.weights` `topic.field.insert` `plot.spline_basis`
`step.title.recurrence_divide_and_conquer` `step.note.recurrence_master_compare` `step.note.recurrence_akra_equation` `step.title.recurrence_case` `step.note.recurrence_growth_case` `check.recurrence_master_exponent` `check.recurrence_master_regularity` `check.recurrence_master_growth` `check.recurrence_akra_exponent` `check.recurrence_akra_growth` `warning.recurrence_akra_numeric_skipped` `topic.field.log_power` `topic.choice.linear` `topic.choice.master` `topic.choice.akra`
`ui.notebook_clear_outputs` `ui.notebook_run_all`
`step.title.discrete_gcd_euclid` `step.title.discrete_gcd_bezout` `step.title.discrete_gcd_lcm` `step.title.discrete_gcd_diophantine` `step.title.discrete_gcd_solutions` `step.note.discrete_gcd_euclid` `step.note.discrete_gcd_bezout` `step.note.discrete_gcd_lcm` `step.note.discrete_gcd_diophantine` `step.note.discrete_gcd_solution_family` `check.discrete_gcd_divides` `check.discrete_gcd_bezout` `check.discrete_gcd_lcm` `check.discrete_gcd_diophantine` `warning.discrete_gcd_lcm_overflow` `warning.discrete_gcd_no_solution`
`step.title.discrete_genfunc_equation` `step.title.discrete_genfunc_partial_fraction` `step.title.discrete_genfunc_closed_form` `step.title.discrete_genfunc_coefficient` `step.title.discrete_genfunc_convolution_rule` `step.title.discrete_genfunc_convolution_coefficients` `step.note.discrete_genfunc_equation` `step.note.discrete_genfunc_partial_fraction` `step.note.discrete_genfunc_closed_form` `step.note.discrete_genfunc_coefficient` `step.note.discrete_genfunc_convolution` `check.discrete_genfunc_series` `check.discrete_genfunc_recurrence` `check.discrete_genfunc_closed_form` `check.discrete_genfunc_convolution` `warning.discrete_genfunc_no_closed_form`
`step.title.discrete_dfs_times` `step.title.discrete_edge_classes` `step.title.discrete_topological` `step.title.discrete_cycle` `step.title.discrete_scc` `step.note.discrete_dfs_times` `step.note.discrete_edge_classes` `step.note.discrete_topological` `step.note.discrete_cycle` `step.note.discrete_scc` `check.discrete_dfs_times` `check.discrete_edge_classes` `check.discrete_topological` `check.discrete_scc` `warning.discrete_graph_cycle`
`step.title.discrete_kruskal_rounds` `step.note.discrete_kruskal_rounds` `check.discrete_kruskal_rounds`
`step.title.discrete_dijkstra_rounds` `step.note.discrete_dijkstra_rounds` `check.discrete_dijkstra_rounds`
`step.title.discrete_permutation_cycles` `step.title.discrete_permutation_order` `step.title.discrete_permutation_composition` `step.title.discrete_permutation_inverse` `step.title.discrete_cayley_table` `step.title.discrete_group_orders` `step.title.discrete_group_structure` `step.title.discrete_group_axiom_failure` `step.title.discrete_subgroup_elements` `step.title.discrete_subgroup_cosets` `step.title.discrete_group_lagrange` `step.note.discrete_permutation_cycles` `step.note.discrete_permutation_order` `step.note.discrete_permutation_composition` `step.note.discrete_permutation_inverse` `step.note.discrete_cayley_table` `step.note.discrete_group_orders` `step.note.discrete_group_structure` `step.note.discrete_group_axiom_failure` `step.note.discrete_subgroup_elements` `step.note.discrete_subgroup_cosets` `step.note.discrete_group_lagrange` `check.discrete_permutation_cycles` `check.discrete_permutation_order` `check.discrete_permutation_parity` `check.discrete_permutation_composition` `check.discrete_permutation_inverse` `check.discrete_cayley_latin` `check.discrete_group_identity` `check.discrete_group_inverses` `check.discrete_group_associative` `check.discrete_group_lagrange` `check.discrete_group_witness` `check.discrete_subgroup_closed` `check.discrete_subgroup_identity` `check.discrete_subgroup_inverse` `check.discrete_subgroup_cosets`
`step.title.prob_joint_marginals` `step.title.prob_joint_moments` `step.title.prob_joint_covariance` `step.title.prob_joint_independence` `step.title.prob_joint_product_table` `step.title.prob_joint_conditional` `step.title.prob_joint_conditional_moments` `step.title.prob_joint_lotus` `step.title.prob_joint_tower` `step.note.prob_joint_marginals` `step.note.prob_joint_moments` `step.note.prob_joint_covariance` `step.note.prob_joint_independence` `step.note.prob_joint_product_table` `step.note.prob_joint_conditional` `step.note.prob_joint_conditional_moments` `step.note.prob_joint_lotus` `step.note.prob_joint_tower` `check.prob_joint_marginals` `check.prob_joint_means` `check.prob_joint_covariance` `check.prob_joint_independence` `check.prob_joint_witness` `check.prob_joint_correlation_bounds` `check.prob_joint_conditional_sums` `check.prob_joint_conditional_mean` `check.prob_joint_tower` `check.prob_joint_expectation` `check.prob_joint_g_values` `warning.prob_joint_zero_variance`
`step.title.prob_expectation_law` `step.title.prob_expectation_mean` `step.title.prob_expectation_second_moment` `step.title.prob_expectation_variance` `step.title.prob_expectation_g_values` `step.title.prob_expectation_lotus` `step.title.prob_expectation_mgf` `step.title.prob_expectation_mgf_value` `step.title.prob_expectation_cgf` `step.title.prob_expectation_cgf_moments` `step.note.prob_expectation_law_pmf` `step.note.prob_expectation_law_pdf` `step.note.prob_expectation_mean_pmf` `step.note.prob_expectation_mean_pdf` `step.note.prob_expectation_second_moment` `step.note.prob_expectation_variance` `step.note.prob_expectation_g_values` `step.note.prob_expectation_lotus` `step.note.prob_expectation_mgf_pmf` `step.note.prob_expectation_mgf_pdf` `step.note.prob_expectation_mgf_numeric` `step.note.prob_expectation_mgf_value` `step.note.prob_expectation_cgf_pmf` `step.note.prob_expectation_cgf_numeric` `step.note.prob_expectation_cgf_moments` `check.prob_expectation_normalization` `check.prob_expectation_mean` `check.prob_expectation_second_moment` `check.prob_expectation_variance` `check.prob_expectation_mean_numeric` `check.prob_expectation_lotus` `check.prob_expectation_lotus_numeric` `check.prob_expectation_mgf_one` `check.prob_expectation_mgf_value` `check.prob_expectation_mgf_positive` `check.prob_expectation_cgf_zero` `check.prob_expectation_cgf_moments` `warning.prob_expectation_normalized_numerically` `warning.prob_expectation_mgf_numeric` `warning.prob_expectation_cgf_numeric`
`step.title.prob_more_law` `step.title.prob_more_certificate` `step.title.prob_more_moments` `step.title.prob_more_variance_identity` `step.title.prob_more_mean_tail` `step.title.prob_more_memoryless` `step.title.prob_more_quantile_definition` `step.title.prob_more_relation_exponential` `step.title.prob_more_relation_chi2` `step.title.prob_more_relation_beta` `step.title.prob_more_relation_uniform` `step.title.prob_more_relation_normal_square` `step.note.prob_more_law_uniform` `step.note.prob_more_law_uniform_disc` `step.note.prob_more_law_exponential` `step.note.prob_more_law_weibull` `step.note.prob_more_law_lognormal` `step.note.prob_more_law_cauchy` `step.note.prob_more_law_laplace` `step.note.prob_more_law_pareto` `step.note.prob_more_law_multinomial` `step.note.prob_more_law_bivariate` `step.note.prob_more_moments_exact` `step.note.prob_more_moments_gamma` `step.note.prob_more_moments_lognormal` `step.note.prob_more_moments_multinomial` `step.note.prob_more_moments_bivariate` `step.note.prob_more_multinomial_singular` `step.note.prob_more_variance_identity` `step.note.prob_more_mean_tail` `step.note.prob_more_pdf_cdf` `step.note.prob_more_pmf_sum` `step.note.prob_more_memoryless` `step.note.prob_more_memoryless_exponential` `step.note.prob_more_memoryless_weibull` `step.note.prob_more_memoryless_pareto` `step.note.prob_more_memoryless_certificate` `step.note.prob_more_quantile_definition` `step.note.prob_more_plackett` `step.note.prob_more_bivariate_marginal` `step.note.prob_more_bivariate_covariance` `step.note.prob_more_multinomial_counts` `step.note.prob_more_relation_exponential` `step.note.prob_more_relation_chi2` `step.note.prob_more_relation_beta` `step.note.prob_more_relation_uniform` `step.note.prob_more_relation_normal_square` `check.prob_more_pdf_cdf_consistent` `check.prob_more_pmf_normalized` `check.prob_more_counts_sum` `check.prob_more_mean_tail` `check.prob_more_variance_identity` `check.prob_more_variance_nonnegative` `check.prob_more_mean_sum` `check.prob_more_memoryless` `check.prob_more_quantile_inverts` `check.prob_more_bivariate_marginal` `check.prob_more_frechet_bound` `check.prob_more_relation_exponential` `check.prob_more_relation_chi2` `check.prob_more_relation_beta` `check.prob_more_relation_uniform` `check.prob_more_relation_normal_square` `warning.prob_more_pmf_rounded`
`step.title.prob_estimation_sample` `step.note.prob_estimation_sample` `step.title.prob_estimation_moments` `step.note.prob_estimation_moments` `step.title.prob_estimation_moments_check` `step.note.prob_estimation_moments_check` `step.title.prob_estimation_mle` `step.note.prob_estimation_mle` `step.title.prob_estimation_score` `step.note.prob_estimation_score` `step.title.prob_estimation_score_value` `step.note.prob_estimation_score_value` `step.title.prob_estimation_constant_sample` `step.note.prob_estimation_constant_sample` `step.title.prob_estimation_bias` `step.note.prob_estimation_bias` `step.title.prob_estimation_mse` `step.note.prob_estimation_mse` `step.title.prob_estimation_fisher` `step.note.prob_estimation_fisher` `step.title.prob_estimation_certificate` `step.note.prob_estimation_fisher_certificate` `step.note.prob_estimation_irregular_certificate` `step.title.prob_estimation_crlb` `step.note.prob_estimation_crlb` `step.title.prob_estimation_efficiency` `step.note.prob_estimation_efficiency` `step.note.prob_estimation_irregular_bound` `step.title.prob_estimation_statistic` `step.note.prob_estimation_statistic` `step.title.prob_estimation_factorisation` `step.note.prob_estimation_factorisation` `step.title.prob_estimation_sufficiency_ratio` `step.note.prob_estimation_sufficiency` `check.prob_estimation_moments` `check.prob_estimation_moments_feasible` `check.prob_estimation_score` `check.prob_estimation_boundary` `check.prob_estimation_boundary_grid` `check.prob_estimation_constant_sample` `check.prob_estimation_mse_identity` `check.prob_estimation_variance_positive` `check.prob_estimation_fisher` `check.prob_estimation_irregular` `check.prob_estimation_fisher_positive` `check.prob_estimation_crlb` `check.prob_estimation_efficiency_positive` `check.prob_estimation_superefficient` `check.prob_estimation_sufficiency` `check.prob_estimation_statistic_finite` `warning.prob_estimation_irregular`
`step.title.prop_test_hypotheses` `step.note.prop_test_hypotheses` `step.title.prop_test_statistic` `step.note.prop_test_statistic_exact` `step.note.prop_test_statistic_normal` `step.title.prop_test_pvalue` `step.note.prop_test_pvalue_exact` `step.note.prop_test_pvalue_normal` `step.title.prop_test_decision` `step.note.prop_test_decision` `check.prob_prop_size` `check.prob_prop_statistic` `check.prob_prop_decision` `check.prob_prop_tail_complement` `check.prob_prop_margins` `check.prob_prop_tail_pair` `check.prob_prop_symmetry` `check.prob_prop_chi_square` `warning.prob_prop_approximation`
`step.title.reg_model` `step.note.reg_model_ols` `step.note.reg_model_vif` `step.note.reg_model_poly` `step.note.reg_model_logistic` `step.title.reg_coefficients` `step.note.reg_coefficients` `step.title.reg_fit` `step.note.reg_fit` `step.title.reg_f_test` `step.note.reg_f_test` `step.title.reg_residuals` `step.note.reg_residuals` `step.title.reg_tests` `step.note.reg_tests` `step.title.reg_intervals` `step.note.reg_intervals` `step.title.reg_vif` `step.note.reg_vif` `step.title.reg_vif_rule` `step.note.reg_vif_rule` `step.title.reg_polynomial` `step.note.reg_polynomial` `step.note.reg_polynomial_fit` `step.title.reg_logistic` `step.note.reg_logistic` `step.title.reg_logistic_fit` `step.note.reg_logistic_fit` `step.title.reg_logistic_check` `step.note.reg_logistic_check` `step.title.reg_odds` `step.note.reg_odds` `check.reg_normal_equations` `check.reg_residual_sum` `check.reg_r_squared` `check.reg_f_identity` `check.reg_se_positive` `check.reg_t_statistic` `check.reg_interval_width` `check.reg_vif` `check.reg_polynomial_fit` `check.reg_logistic_gradient` `check.reg_logistic_deviance` `check.reg_logistic_probabilities` `warning.reg_logistic_numeric`
`step.title.geom_conic_props_type` `step.note.geom_conic_props_type` `step.title.geom_conic_props_axes` `step.note.geom_conic_props_axes` `step.title.geom_conic_props_foci` `step.note.geom_conic_props_foci` `step.title.geom_conic_props_directrix` `step.note.geom_conic_props_directrix` `step.title.geom_conic_props_metric` `step.note.geom_conic_props_metric` `step.title.geom_conic_props_polar` `step.note.geom_conic_props_polar` `step.title.geom_conic_props_polar_line` `step.note.geom_conic_props_polar_line` `step.title.geom_conic_props_polar_tangent_line` `step.note.geom_conic_props_polar_tangent_line` `step.title.geom_conic_props_polar_chord` `step.note.geom_conic_props_polar_chord` `step.title.geom_conic_props_chord` `step.note.geom_conic_props_chord` `step.title.geom_conic_props_contact` `step.note.geom_conic_props_contact` `step.title.geom_conic_props_tangent_lines` `step.note.geom_conic_props_tangent_lines` `step.title.geom_conic_props_reflection_tangent` `step.note.geom_conic_props_reflection_tangent` `step.title.geom_conic_props_reflection_ray` `step.note.geom_conic_props_reflection_ray` `step.title.geom_conic_props_reflection_check` `step.note.geom_conic_props_reflection_check` `check.geom_conic_props_eccentricity` `check.geom_conic_props_focus_directrix` `check.geom_conic_props_latus_rectum` `check.geom_conic_props_polar_incidence` `check.geom_conic_props_polar_symmetry` `check.geom_conic_props_polar_tangent` `check.geom_conic_props_tangent_contact` `check.geom_conic_props_tangent_incidence` `check.geom_conic_props_tangent_discriminant` `check.geom_conic_props_point_on_conic` `check.geom_conic_props_reflection` `check.geom_conic_props_reflection_angle` `warning.geom_conic_props_numeric`
`step.title.geom_riemann_metric` `step.note.geom_riemann_metric` `step.title.geom_riemann_inverse` `step.note.geom_riemann_inverse` `step.title.geom_riemann_symbols` `step.note.geom_riemann_symbols` `step.title.geom_riemann_tensor` `step.note.geom_riemann_tensor` `step.title.geom_riemann_ricci` `step.note.geom_riemann_ricci` `step.title.geom_riemann_geodesic` `step.note.geom_riemann_geodesic` `check.geom_riemann_symmetry` `check.geom_riemann_compatibility` `check.geom_riemann_brioschi` `check.geom_riemann_scalar_trace` `check.geom_riemann_geodesic_euler`
`error.geom_singular_metric` `error.geom_no_real_tangents` `error.geom_point_off_conic` `error.geom_degenerate_conic`
`ui.licences_native` `ui.licences_native_note`
`nav.group.linalg.advanced`
`topic.field.complex_matrix`
`topic.field.complex_matrix.hint`
`topic.field.operation`
`topic.field.matrix_a`
`topic.field.matrix_c`
`topic.field.matrix_q`
`topic.field.matrix_r`
`topic.field.rhs`
`topic.field.rhs.hint`
`topic.field.target_rank`
`topic.field.oversample`
`topic.field.power_iterations`
`topic.field.regularization_lambda`
`topic.field.rel_tol`
`topic.linalg_complex_hermitian.title`
`topic.linalg_complex_hermitian.blurb`
`topic.linalg_schur_polar.title`
`topic.linalg_schur_polar.blurb`
`topic.linalg_schur_polar.operation.schur`
`topic.linalg_schur_polar.operation.polar`
`topic.linalg_generalized_eigen.title`
`topic.linalg_generalized_eigen.blurb`
`topic.linalg_jordan.title`
`topic.linalg_jordan.blurb`
`topic.linalg_preconditioning.title`
`topic.linalg_preconditioning.blurb`
`topic.linalg_krylov.title`
`topic.linalg_krylov.blurb`
`topic.linalg_krylov.method.lanczos`
`topic.linalg_krylov.method.arnoldi`
`topic.linalg_low_rank.title`
`topic.linalg_low_rank.blurb`
`topic.linalg_regularization.title`
`topic.linalg_regularization.blurb`
`topic.linalg_regularization.method.tikhonov`
`topic.linalg_regularization.method.tsvd`
`topic.linalg_matrix_equations.title`
`topic.linalg_matrix_equations.blurb`
`topic.linalg_matrix_equations.method.sylvester`
`topic.linalg_matrix_equations.method.riccati`
`topic.linalg_matrix_functions.title`
`topic.linalg_matrix_functions.blurb`
`topic.linalg_matrix_functions.method.sqrt`
`topic.linalg_matrix_functions.method.log`
`step.title.build_the_low_rank_factors`
`step.title.conjugate_transpose`
`step.title.decompose_the_matrix`
`step.title.evaluate_the_matrix_function`
`step.title.form_the_preconditioner`
`step.title.regularize_the_system`
`step.title.run_the_krylov_iteration`
`step.title.solve_the_matrix_equation`
`step.title.verify_the_factorization`
`check.conjugate_transpose_is_involutive`
`check.generalized_eigenvalues_are_measured`
`check.hermitian_and_unitary_defects_measured`
`check.hermitian_factorization_holds`
`check.jordan_reconstructs_the_matrix`
`check.krylov_residual_is_small`
`check.low_rank_error_within_bound`
`check.matrix_log_round_trip_holds`
`check.matrix_square_root_reconstructs_the_matrix`
`check.polar_factor_is_positive_semidefinite`
`check.polar_factor_is_unitary`
`check.polar_factors_satisfy_a_equals_up`
`check.preconditioned_residual_is_small`
`check.preconditioner_diagonal_is_positive`
`check.qz_reconstructs_both_matrices`
`check.regularized_solution_is_finite`
`check.riccati_residual_is_small`
`check.schur_reconstructs_the_matrix`
`check.sylvester_residual_is_small`
`check.unitary_factor_is_unitary`
`error.linalg_jordan_not_converged`
`error.linalg_krylov_not_converged`
`error.linalg_matrix_exp_overflow`
`error.linalg_matrix_log_branch_cut`
`error.linalg_matrix_log_domain`
`error.linalg_matrix_log_unavailable`
`error.linalg_matrix_sqrt_branch_cut`
`error.linalg_matrix_sqrt_unavailable`
`error.linalg_not_hermitian`
`error.linalg_qz_not_converged`
`error.linalg_riccati_no_stable_subspace`
`error.linalg_riccati_not_converged`
`error.linalg_schur_not_converged`
`error.linalg_svd_unavailable`
`error.linalg_sylvester_singular`
`step.note.conjugate_transpose`
`step.note.verify_the_factorization`
`step.note.decompose_the_matrix`
`step.note.form_the_preconditioner`
`step.note.run_the_algorithm`
`step.note.build_the_low_rank_factors`
`step.note.regularize_the_system`
`step.note.solve_the_matrix_equation`
`step.note.evaluate_the_matrix_function`
`check.the_basis_satisfies_the_equation`
`error.newton_not_converged`
`error.bad_mass_matrix`
`error.inconsistent_initial_condition`
`error.invalid_problem`
`error.max_steps_exceeded`
`error.step_size_underflow`
`error.unsupported_derivative`
`error.incompatible_boundary_data`
`error.cfl_violation`
`error.max_iterations`
`check.the_boundary_conditions_are_satisfied`
`check.the_boundary_conditions_hold`
`check.the_collocation_residual_is_small`
`check.the_greens_function_has_the_expected_jump`
`check.the_observed_order_is_close_to_four`
`check.the_solution_converges`
`check.the_symbolic_residual_is_zero`
`error.bad_boundary_conditions`
`step.title.apply_the_beam_boundary_conditions`
`step.title.check_the_symbolic_residual`
`step.title.construct_the_greens_function`
`step.title.discretize_the_fourth_derivative`
`step.title.find_the_homogeneous_basis`
`step.title.find_the_shooting_slope`
`step.title.integrate_the_initial_value_problem`
`step.title.set_up_the_shooting_problem`
`step.title.solve_the_nonlinear_system`
`step.title.solve_the_pentadiagonal_system`
`step.title.verify_the_shooting_solution`
`step.title.write_the_beam_equation`
`step.title.write_the_collocation_equations`

`check.complex_exponential_is_unitary`
`check.lyapunov_residual_is_small`
`check.lyapunov_solution_is_hermitian`
`check.matrix_exponential_group_holds`
`check.matrix_exponential_inverse_holds`
`check.matrix_exponential_semigroup_holds`
`check.matrix_exponential_transpose_holds`
`check.normal_commutator_is_zero`
`check.normal_spectral_factorization_holds`
`step.note.the_exponential_of_a_complex_matrix`
`step.title.write_the_complex_system`
`step.note.complex_system_is_split_into_real_and_imaginary_parts`
`check.complex_initial_state_matches`
`check.complex_trajectory_is_finite`
`check.complex_refinement_agrees`

`check.geom_betweenness_additivity`
`check.geom_betweenness_collinear`
`check.geom_betweenness_parameter_range`
`check.geom_bounding_box_area_identity`
`check.geom_bounding_box_contains_all`
`check.geom_bounding_box_dimensions_positive`
`check.geom_chord_length_identity`
`check.geom_conformal_angle_preserved`
`check.geom_conformal_derivative_nonzero`
`check.geom_conformal_scale_equality`
`check.geom_conformal_scale_factor`
`check.geom_conformal_tangent_vectors`
`check.geom_distance_squared_identity`
`check.geom_inversion_collinear`
`check.geom_inversion_distance_product`
`check.geom_inversion_involution`
`check.geom_line_circle_distance`
`check.geom_line_circle_points_on_circle`
`check.geom_line_circle_points_on_line`
`check.geom_line_circle_rem_nonnegative`
`check.geom_line_relation_classified`
`check.geom_line_sphere_discriminant_nonnegative`
`check.geom_line_sphere_points_on_line`
`check.geom_line_sphere_points_on_sphere`
`check.geom_line_sphere_quadratic_roots`
`check.geom_lines_parallel_iff_det_zero`
`check.geom_lines_perpendicular_iff_dot_zero`
`check.geom_midpoint_equidistant`
`check.geom_mobius_cross_ratio_invariant`
`check.geom_mobius_denominator_nonzero`
`check.geom_mobius_determinant_nonzero`
`check.geom_mobius_inverse_round_trip`
`check.geom_parallel_line_distance_formula`
`check.geom_parallel_line_distance_positive`
`check.geom_parallel_lines_scale`
`check.geom_point_line_distance_formula`
`check.geom_point_line_perpendicular`
`check.geom_point_line_projection_on_line`
`check.geom_point_polygon_distance_nonnegative`
`check.geom_point_polygon_inside_zero`
`check.geom_point_polygon_on_polygon`
`check.geom_point_segment_distance_squared`
`check.geom_point_segment_orthogonal`
`check.geom_point_segment_valid_parameter`
`check.geom_polyline_turning_bounded`
`check.geom_polyline_turning_full_revolution`
`check.geom_polyline_turning_orientation`
`check.geom_rotation_between_angle`
`check.geom_rotation_between_maps`
`check.geom_rotation_between_orthogonal`
`check.geom_rotation_between_unit`
`check.geom_segment_intersection_on_first`
`check.geom_segment_intersection_on_second`
`check.geom_segment_intersection_orientation`
`check.geom_slerp_angular_interpolation`
`check.geom_slerp_endpoints`
`check.geom_slerp_shortest_arc`
`check.geom_slerp_unit_norm`
`check.geom_so3_det_one`
`check.geom_so3_matrix_matches`
`check.geom_so3_orthogonal`
`check.geom_so3_preserves_norm`
`check.geom_so3_unit_quaternion`
`check.geom_stereographic_plane_identity`
`check.geom_stereographic_pole_excluded`
`check.geom_stereographic_round_trip`
`check.geom_stereographic_unit_sphere`
`check.geom_tetrahedron_centroid_average`
`check.geom_tetrahedron_centroid_inside`
`check.geom_tetrahedron_circumsphere`
`check.geom_tetrahedron_faces_nonnegative`
`check.geom_tetrahedron_inradius_identity`
`check.geom_tetrahedron_surface_sum`
`check.geom_tetrahedron_volume_positive`
`check.geom_two_lines_coplanar_triple_zero`
`check.geom_two_lines_intersect_on_first`
`check.geom_two_lines_intersect_on_second`
`check.geom_two_lines_parallel_class_consistent`
`check.geom_two_lines_parallel_cross_zero`
`check.geom_two_lines_parallel_distance`
`check.geom_two_lines_skew_distance`
`check.geom_two_lines_skew_perpendicular`
`check.geom_two_lines_skew_triple_nonzero`
`check.geom_union_area_bounds`
`check.geom_union_area_identity`
`check.geom_union_boundary_area`
`check.geom_union_vertices_on_boundary`
`error.geom_conformal_critical_point`
`error.geom_degenerate_segment`
`error.geom_degenerate_tetrahedron`
`error.geom_inversion_center`
`error.geom_line_misses_circle`
`error.geom_line_misses_sphere`
`error.geom_lines_not_parallel`
`error.geom_nonconvex_subject`
`error.geom_singular_mobius`
`error.geom_stereographic_north_pole`
`step.note.geom_betweenness_parameter`
`step.note.geom_bounding_box`
`step.note.geom_chord_length`
`step.note.geom_circle_inversion`
`step.note.geom_conformal_angle_preservation`
`step.note.geom_conformal_derivative`
`step.note.geom_inversion_involution`
`step.note.geom_line_circle_distance`
`step.note.geom_line_circle_intersection`
`step.note.geom_line_relation`
`step.note.geom_line_sphere_intersection`
`step.note.geom_line_sphere_quadratic`
`step.note.geom_midpoint_formula`
`step.note.geom_mobius_cross_ratio`
`step.note.geom_mobius_map`
`step.note.geom_parallel_line_distance`
`step.note.geom_point_line_3d_distance`
`step.note.geom_point_line_3d_projection`
`step.note.geom_point_polygon_distance`
`step.note.geom_point_segment_distance`
`step.note.geom_polyline_turning`
`step.note.geom_rotation_between`
`step.note.geom_segment_intersection`
`step.note.geom_slerp_formula`
`step.note.geom_so3_matrix`
`step.note.geom_so3_sandwich`
`step.note.geom_stereographic_forward`
`step.note.geom_stereographic_inverse`
`step.note.geom_tetrahedron_circumsphere`
`step.note.geom_tetrahedron_faces`
`step.note.geom_tetrahedron_volume`
`step.note.geom_two_lines_3d_classification`
`step.note.geom_two_lines_3d_intersection`
`step.note.geom_two_lines_3d_skew`
`step.note.geom_union_area`
`step.note.geom_union_boundary`
`step.title.geom_betweenness_parameter`
`step.title.geom_bounding_box`
`step.title.geom_chord_length`
`step.title.geom_circle_inversion`
`step.title.geom_conformal_angle_preservation`
`step.title.geom_conformal_derivative`
`step.title.geom_distance_formula`
`step.title.geom_inversion_involution`
`step.title.geom_line_circle_distance`
`step.title.geom_line_circle_intersection`
`step.title.geom_line_relation`
`step.title.geom_line_sphere_intersection`
`step.title.geom_line_sphere_quadratic`
`step.title.geom_midpoint_formula`
`step.title.geom_mobius_cross_ratio`
`step.title.geom_mobius_map`
`step.title.geom_parallel_line_distance`
`step.title.geom_point_line_3d_distance`
`step.title.geom_point_line_3d_projection`
`step.title.geom_point_polygon_distance`
`step.title.geom_point_segment_distance`
`step.title.geom_polyline_turning`
`step.title.geom_rotation_between`
`step.title.geom_segment_intersection`
`step.title.geom_slerp_formula`
`step.title.geom_so3_matrix`
`step.title.geom_so3_sandwich`
`step.title.geom_stereographic_forward`
`step.title.geom_stereographic_inverse`
`step.title.geom_tetrahedron_circumsphere`
`step.title.geom_tetrahedron_faces`
`step.title.geom_tetrahedron_volume`
`step.title.geom_two_lines_3d_classification`
`step.title.geom_two_lines_3d_intersection`
`step.title.geom_two_lines_3d_skew`
`step.title.geom_union_area`
`step.title.geom_union_boundary`

`check.all_eigenvalues_inside_gershgorin_disks`
`check.block_schur_determinant_identity`
`check.circulant_dft_eigenpairs`
`check.circulant_is_normal`
`check.det_jacobi_central_difference_matches`
`check.det_jacobi_closed_form_matches_autodiff`
`check.eigen_transforms_spectrum_matches`
`check.eigen_transforms_trace_determinant_invariants`
`check.hadamard_dimensions_match`
`check.hadamard_max_norm_bound`
`check.hadamard_product_is_commutative`
`check.hadamard_transpose_adjoint_identities`
`check.kronecker_adjoint_identity`
`check.kronecker_dimensions_match`
`check.kronecker_trace_identity`
`check.laplacian_is_positive_semidefinite`
`check.laplacian_row_sums_are_zero`
`check.markov_entries_and_row_sums`
`check.markov_spectral_radius_is_one`
`check.markov_stationary_vector`
`check.matrix_sin_cos_pythagorean_identity`
`check.matrix_tree_cofactor_matches_spanning_trees`
`check.orthogonal_determinant_unit_modulus`
`check.orthogonal_matrix_condition`
`check.orthogonal_norm_preservation`
`check.perturbation_backward_error_is_small`
`check.perturbation_forward_error_bound_holds`
`check.projection_matrix_is_idempotent`
`check.projection_matrix_is_symmetric`
`check.projection_matrix_trace_equals_rank`
`check.rotation_angle_matches_entries`
`check.trace_power_central_difference_matches`
`check.trace_power_closed_form_matches_autodiff`
`check.vandermonde_determinant_identity`
`check.vec_axb_identity`
`check.vec_has_column_major_order`
`step.title.apply_jacobi_formula`
`step.title.build_structured_matrix`
`step.title.build_the_kronecker_product`
`step.title.check_markov_conditions`
`step.title.check_orthogonality`
`step.title.compare_transformed_spectra`
`step.title.compute_dft_spectrum`
`step.title.compute_gershgorin_disks`
`step.title.compute_the_hadamard_product`
`step.title.differentiate_with_dual_numbers`
`step.title.extract_rotation_angle`
`step.title.find_stationary_distribution`
`step.title.form_the_schur_complement`
`step.title.partition_the_block_matrix`
`step.title.solve_perturbed_system`
`step.title.vectorize_the_matrix`
`check.dde_first_interval`
`check.dde_step_halving`
`ode.c_energy`
`ode.c_energy_numeric`
`ode.c_energy_numeric_fail`
`ode.c_energy_numeric_ok`
`ode.c_energy_ok`
`ode.n.energy_first_integral`
`ode.n.energy_relation`
`ode.t.energy_first_integral`
`ode.t.energy_relation`
`step.title.dde_method_of_steps`
`step.title.dde_step_halving`
`check.discrete_fibonacci_cassini`
`check.discrete_fibonacci_gcd`
`check.discrete_finite_euler`
`check.discrete_finite_fermat`
`check.discrete_finite_fermat_wilson`
`check.discrete_finite_group_sum`
`check.discrete_finite_poly_degree`
`check.discrete_finite_poly_product`
`check.discrete_finite_primitive_generator`
`check.discrete_finite_primitive_order`
`check.discrete_finite_square_root`
`check.discrete_finite_wilson`
`check.discrete_isqrt_bounds`
`check.discrete_isqrt_identity`
`check.discrete_nextprime`
`check.discrete_pell_fundamental`
`check.discrete_pell_norm`
`step.note.discrete_fibonacci_cassini`
`step.note.discrete_fibonacci_identities`
`step.note.discrete_finite_euler`
`step.note.discrete_finite_fermat`
`step.note.discrete_finite_poly_factor`
`step.note.discrete_finite_primitive_root`
`step.note.discrete_finite_wilson`
`step.note.discrete_isqrt`
`step.note.discrete_nextprime`
`step.note.discrete_pell_continued_fraction`
`step.note.discrete_pell_powers`
`step.title.discrete_fibonacci_cassini`
`step.title.discrete_fibonacci_identities`
`step.title.discrete_finite_euler`
`step.title.discrete_finite_fermat`
`step.title.discrete_finite_poly_factor`
`step.title.discrete_finite_primitive_root`
`step.title.discrete_finite_wilson`
`step.title.discrete_isqrt`
`step.title.discrete_nextprime`
`step.title.discrete_pell_continued_fraction`
`step.title.discrete_pell_powers`
`check.complex_cauchy_integral_converges`
`check.complex_cauchy_integral_formula`
`check.complex_cauchy_riemann_ux_equals_vy`
`check.complex_cauchy_riemann_uy_equals_neg_vx`
`check.complex_harmonic_conjugate_cauchy_riemann`
`check.complex_harmonic_laplacian_zero`
`check.complex_residue_contour`
`check.complex_residue_symbolic`
`check.complex_transcendental_euler`
`check.complex_transcendental_exp_log`
`check.complex_transcendental_pythagorean`
`check.ineq_numeric_am_gm`
`check.ineq_numeric_cauchy_schwarz`
`check.ineq_numeric_triangle`
`check.ineq_symbolic_sos`
`check.opt_convex_hessian_positive_definite`
`check.opt_convex_neighborhood_minimum`
`check.opt_convex_stationary_gradient`
`check.opt_kkt_primal_feasibility`
`check.opt_kkt_stationarity`
`check.opt_rayleigh_bounds`
`check.opt_rayleigh_extremal_eigenvectors`
`step.note.complex_cauchy_riemann_conditions`
`step.note.complex_conjugate_construction`
`step.note.complex_contour_parameterization`
`step.note.complex_laplacian_zero`
`step.note.complex_residue_definition`
`step.note.complex_trapezoidal_rule`
`step.title.complex_analytic_derivative`
`step.title.complex_contour_integral`
`step.title.complex_contour_setup`
`step.title.complex_harmonic_conjugate`
`step.title.complex_laplacian`
`step.title.complex_residue_contour`
`step.title.complex_residue_definition`
`step.title.complex_transcendental_identities`
`step.title.complex_transcendental_values`
`step.title.complex_write_cauchy_riemann`
