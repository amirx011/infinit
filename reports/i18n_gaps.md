# Translation gaps

Every catalogue (`app/assets/i18n/*.json`) carries the same keys, so the app
never shows a raw key. This file records the keys whose *value* is still
English in a non-English catalogue; a native speaker should replace them.

Generated after the error-code sweep of phases 2 and 3, which added 40 keys
(36 engine failure codes, `error.bad_profile`, `check.non_hyperbolic_equilibria_are_flagged`,
`step.title.bertrand_series`, `step.note.bertrand_series`) and corrected two
outdated linalg messages.

## Fully translated

- `en.json` — source language.
- `fa.json` — Persian, written register, checked by the L0/L1 guard.

## English fallback (needs translation)

The following catalogues are translated for the older keys but carry English
for the 40 keys added in this sweep (`error.bad_arguments` …
`check.non_hyperbolic_equilibria_are_flagged`) and for the two corrected
messages `error.linalg_too_large`, `error.linalg_fft_length`:

`ar`, `de`, `es`, `fr`, `hi`, `ja`, `pt`, `ru`, `tr`, `zh`.

That is 40 keys × 10 catalogues = 400 strings. They are user-facing only on an
engine error, and they are correct English, so nothing is broken; the gap is
purely one of language coverage.

## UI redesign keys

The UI redesign added these 152 keys to `en.json` and `fa.json` only; the ten
other catalogues fall back to English until a translator fills them (1,520
strings). The first group is the shell and input workbench:

`ui.recent_problems`, `ui.favorite_problems`, `ui.unknown_workbench`,
`ui.data`, `ui.data_subtitle`, `ui.clear_history`, `ui.clear_favorites`,
`ui.history_cleared`, `ui.favorites_cleared`, `ui.recent_count`,
`ui.favorite_count`, `ui.about_app_version`, `ui.about_engine_version`,
`ui.input_problem_unclosed`, `ui.input_problem_extra`,
`ui.input_problem_trailing`, `ui.input_problem_decimal`, `ui.show_keypad`,
`ui.hide_keypad`, `ui.preview`, `ui.preview_unavailable`,
`ui.browse_modules`, `ui.browse_modules_subtitle`, `ui.verified`,
`ui.answer_appears_here`, `ui.type_an_equation_and_solve`,
`ui.type_an_integral_and_solve`.

The result experience added 71:

- `ui.method.<id>` (20) — the method names for ODE and integral solvers.
- `ui.why.<id>` (29) — one sentence per method explaining why it was chosen;
  nine of them are integral methods (`substitution`, `parts`, `rational`,
  `trig`, `table`, `sum`, `expand`, `constant`, `definite`).
- `ui.expand_all`, `ui.collapse_all`.
- `ui.problem`, `ui.answer`, `ui.method`, `ui.share`, `ui.share_solution`,
  `ui.share_hint`, `ui.copy_answer`, `ui.copy_latex`, `ui.edit_input`,
  `ui.save_problem`, `ui.saved_problem`.
- `ui.engine_timed_out`, `ui.cancelled`, `ui.plot_timed_out`, `ui.try_again`,
  `ui.try_a_smaller_interval`, `ui.could_not_draw_the_plot`.
- `ui.hint_simplify_or_numeric`, `ui.hint_unsupported_family`,
  `ui.hint_check_syntax`.

The Settings phase added 35 more, all user-facing on the new Recognition
section and the desktop model-manager preview:

`ui.recognition`, `ui.recognition_subtitle`, `ui.recognizer_builtin`,
`ui.recognizer_builtin_subtitle`, `ui.manage_models`,
`ui.manage_models_subtitle`, `ui.manage_models_desktop_only`,
`ui.model_manager_title`, `ui.model_manager_subtitle`,
`ui.model_preview_notice`, `ui.model_status_active`,
`ui.model_status_installed`, `ui.model_status_available`,
`ui.model_status_incompatible`, `ui.model_install`, `ui.model_activate`,
`ui.model_remove`, `ui.model_test_speed`, `ui.model_import`, `ui.model_size`,
`ui.model_ram`, `ui.model_license`, `ui.model_accuracy`, `ui.model_speed`,
`ui.model_test_result`, `ui.model_action_failed`, `ui.model_install_failed`,
`ui.model_import_failed`, `ui.model_not_found`,
`ui.model_builtin_cannot_be_removed`, `ui.model_needs_more_ram`,
`ui.model_builtin_desc`, `ui.model_pix2text_desc`,
`ui.model_pix2text_fp32_desc`, `ui.model_imported_desc`.

The model-manager screen is compiled out unless the build passes
`--dart-define=INFINIT_MODEL_MANAGER=true`, so the ten fallback catalogues only
show these strings in a preview build.

The language group added two: `ui.persian_digits`,
`ui.persian_digits_subtitle`.

The onboarding cards added ten: `ui.onboarding_title_1`, `ui.onboarding_body_1`,
`ui.onboarding_title_2`, `ui.onboarding_body_2`, `ui.onboarding_title_3`,
`ui.onboarding_body_3`, `ui.onboarding_skip`, `ui.onboarding_back`,
`ui.onboarding_next`, `ui.onboarding_start`.

The two-pane workbench added seven: `ui.resize_panes`, `ui.solve_shortcut`,
`ui.focus_input_shortcut`, `ui.clear_input_shortcut`, and the empty-state
messages `ui.type_a_limit_and_solve`, `ui.type_a_series_and_solve`,
`ui.type_a_function_and_a_centre_and_solve`.

## Complete list

Every key below is present in `en.json` and `fa.json` and awaiting the other
ten catalogues. The parity test (`app/test/i18n_parity_test.dart`) fails if a
missing key is not on this page, or if a key listed here is no longer missing.

`ui.about_app_version` `ui.about_engine_version` `ui.answer` `ui.answer_appears_here`
`ui.browse_modules` `ui.browse_modules_subtitle` `ui.cancelled` `ui.clear_favorites`
`ui.clear_history` `ui.clear_input_shortcut` `ui.collapse_all` `ui.copy_answer`
`ui.copy_latex` `ui.could_not_draw_the_plot` `ui.data` `ui.data_subtitle`
`ui.edit_input` `ui.engine_timed_out` `ui.expand_all` `ui.favorite_count`
`ui.favorite_problems` `ui.favorites_cleared` `ui.focus_input_shortcut` `ui.hide_keypad`
`ui.hint_check_syntax` `ui.hint_simplify_or_numeric` `ui.hint_unsupported_family` `ui.history_cleared`
`ui.input_problem_decimal` `ui.input_problem_extra` `ui.input_problem_trailing` `ui.input_problem_unclosed`
`ui.manage_models` `ui.manage_models_desktop_only` `ui.manage_models_subtitle` `ui.method`
`ui.method.bernoulli` `ui.method.cauchy_euler` `ui.method.characteristic_equation` `ui.method.clairaut`
`ui.method.direct_integration` `ui.method.exact` `ui.method.homogeneous_substitution` `ui.method.implicit`
`ui.method.integrating_factor` `ui.method.lagrange` `ui.method.linear_substitution` `ui.method.numeric`
`ui.method.reduction_of_order` `ui.method.rewrite` `ui.method.riccati` `ui.method.runge_kutta`
`ui.method.separable` `ui.method.special_function` `ui.method.undetermined_coefficients` `ui.method.variation_of_parameters`
`ui.model_accuracy` `ui.model_action_failed` `ui.model_activate` `ui.model_builtin_cannot_be_removed`
`ui.model_builtin_desc` `ui.model_import` `ui.model_import_failed` `ui.model_imported_desc`
`ui.model_install` `ui.model_install_failed` `ui.model_license` `ui.model_manager_subtitle`
`ui.model_manager_title` `ui.model_needs_more_ram` `ui.model_not_found` `ui.model_pix2text_desc`
`ui.model_pix2text_fp32_desc` `ui.model_preview_notice` `ui.model_ram` `ui.model_remove`
`ui.model_size` `ui.model_speed` `ui.model_status_active` `ui.model_status_available`
`ui.model_status_incompatible` `ui.model_status_installed` `ui.model_test_result` `ui.model_test_speed`
`ui.onboarding_back` `ui.onboarding_body_1` `ui.onboarding_body_2` `ui.onboarding_body_3`
`ui.onboarding_next` `ui.onboarding_skip` `ui.onboarding_start` `ui.onboarding_title_1`
`ui.onboarding_title_2` `ui.onboarding_title_3` `ui.persian_digits` `ui.persian_digits_subtitle`
`ui.plot_timed_out` `ui.preview` `ui.preview_unavailable` `ui.problem`
`ui.recent_count` `ui.recent_problems` `ui.recognition` `ui.recognition_subtitle`
`ui.recognizer_builtin` `ui.recognizer_builtin_subtitle` `ui.resize_panes` `ui.save_problem`
`ui.saved_problem` `ui.share` `ui.share_hint` `ui.share_solution`
`ui.show_keypad` `ui.solve_shortcut` `ui.try_a_smaller_interval` `ui.try_again`
`ui.type_a_function_and_a_centre_and_solve` `ui.type_a_limit_and_solve` `ui.type_a_series_and_solve` `ui.type_an_equation_and_solve`
`ui.type_an_integral_and_solve` `ui.unknown_workbench` `ui.verified` `ui.why.bernoulli`
`ui.why.cauchy_euler` `ui.why.characteristic_equation` `ui.why.clairaut` `ui.why.constant`
`ui.why.definite` `ui.why.direct_integration` `ui.why.exact` `ui.why.expand`
`ui.why.homogeneous_substitution` `ui.why.implicit` `ui.why.integrating_factor` `ui.why.lagrange`
`ui.why.linear_substitution` `ui.why.numeric` `ui.why.parts` `ui.why.rational`
`ui.why.reduction_of_order` `ui.why.rewrite` `ui.why.riccati` `ui.why.runge_kutta`
`ui.why.separable` `ui.why.special_function` `ui.why.substitution` `ui.why.sum`
`ui.why.table` `ui.why.trig` `ui.why.undetermined_coefficients` `ui.why.variation_of_parameters`

