# Translation gaps

The source catalogue is `app/assets/i18n/en.json`; `fa.json` is complete. Every
catalogue carries the same keys, so the app never shows a raw key, but the ten
other catalogues lag in two ways, both measured in `reports/i18n_audit.md`:

1. **Keys added by the recent work** are absent, and the app falls back to the
   English value. There are 744 such keys today (7, 440 strings over ten
   catalogues); they are listed at the end of this file.
2. **Older sentences are still English words in a translated file.** The ten
   catalogues translate the main UI, but 2, 532 to 2, 572 sentences each are
   byte-for-byte English: solver steps, study articles, theorem statements, check descriptions and many field descriptions. That is 25, 424 strings in
   total, recorded per language in `i18n_english_fallback_baseline.txt`.

Nothing is broken by (2): the sentence is correct English and the interface
still works. It is a language-coverage gap, not a wrong answer. The guard
(`python/tests/test_i18n_guard.py`) fails if the number grows, so no new
untranslated string can sneak in; translating one lowers the baseline.

## Fully translated

- `en.json` — source language (4, 830 keys).
- `fa.json` — Persian, written register, complete and checked by the L0/L1
  guard. It keeps three English proper nouns on purpose: `LaTeX`, `Otsu` and
  `Sauvola` (`scan.lab.*`).

## English prose per catalogue

| Catalogue | Keys | Missing keys | English sentences |
| --- | ---: | ---: | ---: |
| `ar` | 4, 086 | 744 | 2, 532 |
| `de` | 4, 086 | 744 | 2, 569 |
| `es` | 4, 086 | 744 | 2, 543 |
| `fr` | 4, 086 | 744 | 2, 572 |
| `hi` | 4, 086 | 744 | 2, 532 |
| `ja` | 4, 086 | 744 | 2, 532 |
| `pt` | 4, 086 | 744 | 2, 540 |
| `ru` | 4, 086 | 744 | 2, 531 |
| `tr` | 4, 086 | 744 | 2, 540 |
| `zh` | 4, 086 | 744 | 2, 533 |

The shape is the same in every one of them (counts from `de`): solver steps,
study articles, UI descriptions, ODE notes, topic notes, error sentences,
theorem statements, check descriptions, scanner labels, curriculum notes and
smaller groups. The Phase 2 geometry workbenches add topic, field, choice,
step, check, warning and error strings to the same groups.

The 733 missing keys are the work of recent UI work: shell, input
workbench, result actions, method names and reasons, curriculum topics,
Persian numerals and the Phase 2 geometry workbenches. They are listed
below; the parity test (`app/test/i18n_parity_test.dart`) fails if a missing
key is not on this page, or if a key listed here is no longer missing.

## Complete list

Every key below is present in `en.json` and `fa.json` and awaiting the other
ten catalogues. The parity test (`app/test/i18n_parity_test.dart`) fails if a
missing key is not on this page, or if a key listed here is no longer missing.

`scan.board_unreadable` `scan.low_confidence` `scan.matrix.paste`
`scan.read_by.template` `scan.result.not_found` `ui.about.app_licence`
`ui.about.engine` `ui.about.engine_missing` `ui.about.privacy_body`
`ui.about.privacy_title` `ui.about.tagline` `ui.about.third_party`
`ui.about.third_party_subtitle` `ui.about.version` `ui.about_engine_version`
`ui.add_to_favorites` `ui.all_areas` `ui.all_modules` `ui.answer` `ui.answer_appears_here`
`ui.approximate_rk4` `ui.area.applications` `ui.area.applications.blurb` `ui.area.calculus`
`ui.area.calculus.blurb` `ui.area.de` `ui.area.de.blurb` `ui.area.geometry`
`ui.area.geometry.blurb` `ui.area.linalg` `ui.area.linalg.blurb` `ui.area.workbenches`
`ui.area.workbenches.blurb` `ui.areas` `ui.ask_hint` `ui.ask_scan` `ui.ask_type`
`ui.ask_write` `ui.browse_modules` `ui.browse_modules_subtitle` `ui.cancelled`
`ui.check_by_substitution` `ui.clear_favorites` `ui.clear_history` `ui.clear_input_shortcut`
`ui.collapse_all` `ui.continue` `ui.copy_answer` `ui.copy_latex`
`ui.could_not_draw_the_plot` `ui.data` `ui.data_subtitle` `ui.delete` `ui.edit_input`
`ui.engine_timed_out` `ui.example.derivative` `ui.example.integral`
`ui.example.second_order` `ui.example.separable` `ui.example.series` `ui.expand_all`
`ui.families` `ui.favorite_count` `ui.favorite_problems` `ui.favorites_cleared`
`ui.first_order_not_matched` `ui.focus_input_shortcut` `ui.graph` `ui.hide_keypad`
`ui.higher_order_not_matched` `ui.hint_check_syntax` `ui.hint_simplify_or_numeric`
`ui.hint_unsupported_family` `ui.history` `ui.history_cleared` `ui.history_empty`
`ui.history_row_removed` `ui.input_problem_decimal` `ui.input_problem_extra`
`ui.input_problem_trailing` `ui.input_problem_unclosed` `ui.keypad_calculus`
`ui.keypad_functions` `ui.keypad_letters` `ui.keypad_numbers` `ui.keypad_symbols` `ui.lab`
`ui.licences_app` `ui.licences_font_note` `ui.licences_fonts`
`ui.licences_offline` `ui.licences_packages`
`ui.licences_packages_subtitle` `ui.licences_page_title` `ui.licences_subtitle`
`ui.licences_view` `ui.method` `ui.method.bernoulli` `ui.method.cauchy_euler`
`ui.method.characteristic_equation` `ui.method.clairaut` `ui.method.direct_integration`
`ui.method.exact` `ui.method.homogeneous_substitution` `ui.method.implicit`
`ui.method.integrating_factor` `ui.method.lagrange` `ui.method.linear_substitution`
`ui.method.numeric` `ui.method.reduction_of_order` `ui.method.rewrite` `ui.method.riccati`
`ui.method.runge_kutta` `ui.method.separable` `ui.method.special_function`
`ui.method.undetermined_coefficients` `ui.method.variation_of_parameters`
`ui.no_favorites_yet` `ui.no_history_matches`
`ui.numeric_graph_note` `ui.persian_digits` `ui.persian_digits_subtitle` `ui.plot_timed_out`
`ui.preview` `ui.preview_unavailable` `ui.problem` `ui.quick_areas` `ui.recent_count`
`ui.recent_problems` `ui.recognition` `ui.recognition_subtitle` `ui.recognizer_builtin` `ui.recognizer_builtin_subtitle` `ui.remove_from_favorites` `ui.resize_panes`
`ui.save_problem` `ui.saved_problem` `ui.search_history` `ui.see_all` `ui.show_keypad` `ui.solve_shortcut` `ui.steps`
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
