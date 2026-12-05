# Translation gaps

The source catalogue is `app/assets/i18n/en.json`; `fa.json` is complete. Every
catalogue carries the same keys, so the app never shows a raw key, but the ten
other catalogues lag in two ways, both measured in `reports/i18n_audit.md`:

1. **Keys added by the recent work** are absent, and the app falls back to the
   English value. There are 185 such keys today (1, 850 strings over ten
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

- `en.json` — source language (4, 271 keys).
- `fa.json` — Persian, written register, complete and checked by the L0/L1
  guard. It keeps three English proper nouns on purpose: `LaTeX`, `Otsu` and
  `Sauvola` (`scan.lab.*`).

## English prose per catalogue

| Catalogue | Keys | Missing keys | English sentences |
| --- | ---: | ---: | ---: |
| `ar` | 4, 086 | 185 | 2, 532 |
| `de` | 4, 086 | 185 | 2, 569 |
| `es` | 4, 086 | 185 | 2, 543 |
| `fr` | 4, 086 | 185 | 2, 572 |
| `hi` | 4, 086 | 185 | 2, 532 |
| `ja` | 4, 086 | 185 | 2, 532 |
| `pt` | 4, 086 | 185 | 2, 540 |
| `ru` | 4, 086 | 185 | 2, 531 |
| `tr` | 4, 086 | 185 | 2, 540 |
| `zh` | 4, 086 | 185 | 2, 533 |

The shape is the same in every one of them (counts from `de`): 606 solver-step
sentences, 542 study-article sentences, 498 UI descriptions, 252 ODE notes, 198 topic notes, 135 error sentences, 117 theorem statements, 107 check
descriptions, 51 scanner labels, 38 curriculum notes and 19 smaller groups.

The 185 missing keys are the work of recent UI work: shell, input
workbench, result actions, method names and reasons, curriculum topics and
Persian numerals. They are listed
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
